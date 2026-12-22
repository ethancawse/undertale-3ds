// ===[ Neon-X / Neon-H: Phase 1 compact deferred recorder, 2-level rule cache & PMU profiler ]===
// Included at the very end of platform/3ds/diag/ctr_m0b_twocam.inc (compiled inside z_battlesplit.c).
#include "ctr_neonx.h"

#if NEONX_ACTIVE

#define NX_M0B_CODE __attribute__((noinline, section(".text.hot.neonx")))
// (cold code in .text.neonx_cold: .text.cold.<name> is the frozen layout's closed shared-page list, late_order.py)
#define NX_M0B_COLD __attribute__((noinline, section(".text.neonx_cold")))
#define NX_M0B_INL  static inline __attribute__((always_inline))

#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
// Same private build-time battle-background grid runs (tools/aot/pixgrid.py) copied into CTRPORT_BUILD_ID_DIR.
static const uint32_t nhPixgridRuns[23] = {
#include "pixgrid_runs.inc"
};
#endif

enum {
    NX_OR_UNKNOWN = 0,     // not yet queried
    NX_OR_FIXED,           // legacy: always plain mask (no stay, no margin)
    NX_OR_FIXED_SAFE_SM,   // legacy: plain mask when below viewY + 2.5*cy
    NX_OR_INST_Y,          // INSTANCE_ROW: inst->y >= line0 ? mask0 : mask1
    NX_OR_BOUNDS_Y,        // CALL_BOUNDS: bTop >= line0 ? mask0 : bBot <= line1 ? mask1 : ask
    NX_OR_CUSTOM_FIXED,    // legacy: fixed custom camera set via ruleCust[custSlot]
    NX_OR_CUSTOM_SAFE_SM,  // legacy: fixed custom camera set when below viewY + 2.5*cy
    NX_OR_REPEAT_ONCE,     // repeat_once placement (Omega's knives and books): kept refusal, the cameras draw its copies
    NX_OR_LATCH,           // LANDED/UNLANDED bullet latch (TwoCam_latchHook)
    NX_OR_PLACE,           // NH_RULE_V2: persistent site -> place0 (resolved O(1) via placeMap[place0]!)
    NX_OR_RES_ROW,         // NH_RULE_V3: persistent resolver row (reads frame->line[resId] live; INST_Y/CALL_BOUNDS/COVER)
    NX_OR_ASG_EMBER,       // D1 (embership): Split G100's ember, its draws decided by CtrAsgEmber_nxWay (ctr_m0b_twocam.inc)
    NX_OR_NATIVE_STRIKE,   // declared fixed Bottom site, with an additional native Top draw
};

// Transient resolver result, consumed before stock recording. Outside the base and custom mask ranges.
enum { NX_TAG_NATIVE_STRIKE = 0xfau, NX_HOOK_BOXEDGE = 2u };
// Packed V3 resolver payload (shares 16-byte union with legacy fields -> 0 extra bytes in NxObjRule/NxSiteRule!).
typedef struct {
    uint16_t resId;        // index into m->frame.line[resId][0..1]
    uint8_t  subKind;      // COMPOSE_SPEC_RULE_INSTANCE_ROW / CALL_BOUNDS / COVER
    uint8_t  known;        // r->known bitmask
    uint8_t  place2;       // CALL_BOUNDS unknown bounds branch
    uint8_t  place3;       // CALL_BOUNDS straddle branch
    uint8_t  stayMask;     // bit k: branch k's placement has a stay twin
    uint8_t  coverFill;    // COVER: 1 if place0 is COMPOSE_OP_FILL
    uint16_t nextResId;    // chained else:next resolver line index (0xFFFF if none)
    uint8_t  nextKind;     // chained kind (0=none, 1=INST_ROW, 2=CALL_BOUNDS)
    uint8_t  nextFlags;    // bit 0: straddle, bits 1..4: known, bit 5: any branch stay
    uint8_t  nextPlace[4]; // chained placements (0xFF if miss)
} NxV3Rule;

// Compact 24-byte object rule (down from ~104 bytes: saves ~164 KB of D-cache footprint!).
typedef struct {
    uint8_t  kind;       // NX_OR_*
    uint8_t  mask0;      // primary camera mask (or branch 0 / landedMask)
    uint8_t  mask1;      // branch 1 / unlandedMask
    uint8_t  flags;      // bit 0: stay, bit 1: margin, bit 2: straddle/callWide, bit 3: spriteOnly
    uint8_t  place0;
    uint8_t  place1;
    uint8_t  custSlot;   // index into nx->ruleCust[] (for legacy CUSTOM_*)
    uint8_t  marginMask;
    union {
        struct {
            int32_t  minLandRow; // for NX_OR_LATCH
            uint32_t auxGen;     // custGen (CUSTOM/LATCH) or lineGen (INST_Y/BOUNDS_Y)
            float    line0;
            float    line1;
        };
        NxV3Rule v3;
    };
} NxObjRule;

// Compact 28-byte direct-mapped (obj, siteKey) rule for non-OBJWIDE sprites AND rect/text/line/part/tri!
typedef struct {
    uint32_t gen;        // matches topoGen (V2/V3) or ruleGen (legacy)
    uint32_t key;        // Compose_siteKey (ev | call<<8 | asset<<16)
    uint16_t obj;
    uint8_t  kind;
    uint8_t  mask0;
    uint8_t  mask1;
    uint8_t  flags;
    uint8_t  place0;
    uint8_t  place1;
    uint8_t  marginMask;
    uint8_t  pad[3];
    union {
        struct {
            int32_t  minLandRow;
            uint32_t auxGen;
            float    line0;
            float    line1;
        };
        NxV3Rule v3;
    };
} NxSiteRule;

typedef struct {
    uint8_t      count;
    uint8_t      pad[3];
    TwoCamCamera cam[TWOCAM_MAX];
} NxRuleCust;

// Per-placement (32 max!) answer cache invalidated only when geomGen changes (camera move/clip/alpha).
// kind: 0=fallback, 1=plain base mask, 2=custom cams, 3=culled (0xFF), 4=fadeMixed split,
//       6=COMPOSE_PANEL_GROUP (offscreen target), 7=hazard latch (GATED/LANDS)
typedef struct {
    uint32_t     placeGen;
    uint32_t     sliceGen;
    uint8_t      kind;
    uint8_t      mask;       // kind==1: base mask; kind==7: landedMask
    uint8_t      custN;      // kind==2: count in cust[]; kind==7: unlandedMask
    uint8_t      sliceTag;   // cached 0x80|customIdx valid while sliceGen == nx->sliceGen
    float        alphaMul;   // kind==1 or 2 uniform alpha multiplier
    TwoCamCamera cust[TWOCAM_MAX];
    uint8_t      fadeN;      // kind==4: per-camera fade entries; kind==6: extra non-group disjoint copies
    uint8_t      fadeBit[TWOCAM_MAX];    // base camera bit mask (when fadeIsCust==0)
    uint8_t      fadeIsCust[TWOCAM_MAX]; // 1 if uses cust[k]
    float        fadeMul[TWOCAM_MAX];
    uint8_t      grpMask;    // kind==6: COMPOSE_PANEL_GROUP channel bitmask (piece->alpha)
    uint8_t      padG[3];
    int16_t      grpClip[4]; // kind==6: PC pixel clip [x0, y0, x1, y1]
    int32_t      minLandRow; // kind==7: latch threshold row
} NxPlaceMap;

typedef struct {
    uint8_t count;
    uint8_t grpMask;
    int16_t grpClip[4];
    uint8_t tag[TWOCAM_MAX];
    float   mul[TWOCAM_MAX];
    const NxPlaceMap* pm; // the placement the split came from (its copies' camera sets: nhGroupCopies)
    uint8_t place;        // a group run's place (0xFB): credited when the run admits the draw (nhGroupCredit)
    const Instance* land; // and the instance its ask would land then (none from a cached lookup)
} NxFadeSplit;

// Logical topology signature: everything Compose_specPlace(frame, site, NULL, &flags) reads.
// Immune to screen shake, box resize, the lift probe, phaseT, clips, line, alpha, and ticking probes!
typedef struct {
    int16_t     room, group;
    uint32_t    battleGen;
    const void* interval;
    uint8_t     phase;
    uint8_t     held;
    uint8_t     panels;
    uint8_t     groupCount;
    uint8_t     placementCount;
    uint8_t     camCount;
    uint8_t     camOnAndHook; // camera bits at the bottom; drawHookOn at bit 7
    uint8_t     camPanelMask;
    uint32_t    tailGen; // ComposeTails.gen; uses the space formerly taken by drawHookOn and padding
    uint32_t    stayMask;
    uint8_t     on[COMPOSE_MAX_RESOLVERS + 1];
} NxTopoSig;

// Frame geometry/alpha signature: invalidates only placeMap[32] under NH_RULE_V2 (or all rules in legacy v117).
typedef struct {
    uint8_t  phaseT;
    uint8_t  alpha[2];
    uint8_t  splitTop;
    uint8_t  splitPlace;
    uint8_t  pad[3];
    int32_t  splitLift, splitRide;
    uint64_t nodes;
    uint64_t probeHave;
    uint32_t mapKey;
    uint32_t lineHash;
    uint32_t frameHash;
    float    cy;
} NxGeomSig;

// Zero-cost-when-off lazy-allocated sub-frame + ARM11 PMU profiler (NH_PROF).
enum { NH_PROF_SPIKES = 12 };
typedef struct {
    int32_t  gameFrame;
    uint32_t tView, tRecHit, tRecMiss, tSync, tStrips, tKick, tReplay;
    uint16_t cmds, syncs, misses, stripFalls;
} NhSpikeRec;

typedef struct {
    int8_t       pmuActive; // 0=untried, 1=active, -1=unavailable/emu
    uint8_t      ev0, ev1;
    uint8_t      inProfCall;
    DataWin*     dw;
    uint32_t     frames;
    uint64_t     tBeginFrame, tBeginView, tEndView;
    uint64_t     sumPreView, sumView, sumPostView;
    uint64_t     sumRecHit, sumRecMissSpr, sumRecMissOth;
    uint64_t     sumSyncFlush, sumSyncPrev;
    uint64_t     sumStripsRec, sumStripsKick, sumReplay;
    uint64_t     sumViewCyc, sumViewEv0, sumViewEv1;
    uint64_t     sumRepCyc, sumRepEv0, sumRepEv1;
    uint32_t     viewStartCyc, viewStartEv0, viewStartEv1;
    // Per-frame deltas for worst-frame and spike capture (no logInfo during play!)
    uint64_t     fRecHit, fRecMiss, fSync, fStrips, fKick, fReplay;
    uint32_t     fCmds, fSyncs, fMisses, fStripFalls;
    NhSpikeRec   worst;
    NhSpikeRec   spikes[NH_PROF_SPIKES];
    uint32_t     spikeN;
    uint32_t     stripFailWhy[8]; // 0=n, 1=nohookRoom, 2=exc/need, 3=route, 4=keep/stay, 5=fadeMix, 6=reflFail, 7=other
    uint32_t     stripFail6Sub[4]; // 0=bad/odd, 1=partYBounds, 2=marginY, 3=room/custom
    uint32_t     syncCallCnt[8];  // 0=spr 1=part 2=rect 3=line 4=tri 5=text 6=strip 7=other
    uint32_t     missCallCnt[8];
    uint32_t     objMiss[NX_MAX_OBJS];
    uint32_t     objSyncCnt[NX_MAX_OBJS];
    uint64_t     objSyncTicks[NX_MAX_OBJS];
    NxReplayProf rep;
} NxProf;

typedef struct {
    uint32_t genSoul;
    int32_t  item;
} NhAdmitItemSlot;

typedef struct {
    uint8_t         active;      // deferred recording installed for this frame
    uint8_t         inView;      // inside the primary beginView .. endView (whether or not a replay could draw there)
    uint8_t         onApp;       // the prepared App target and stock ownership permit recording (CtrNeonX_recordReady)
    uint8_t         inFlush;     // reentrancy guard
    uint8_t         sigValid;
    uint8_t         allMask;     // t->mask
    uint8_t         topMask;
    uint8_t         botMask;     // bits of t->pair.cam[] on BOTTOM panel
    uint8_t         beganPrimary; // only a leading App clear can seed the primary view's Bottom colour (Omega's, G100's)
    uint8_t         camValid;
    uint8_t         useBuckets;
    uint8_t         fillPanels;
    uint8_t         hasCustom;
    uint8_t         hasOpaqueCover;
    uint8_t         ruleCustN;
    uint8_t         hasGroup;    // current flush slice drew into grp->target
    uint8_t         grpOpen;     // currently inside a contiguous group-target run
    uint8_t         grpClosed;   // a group-target run already closed in this slice (flush before starting a 2nd)
    uint8_t         grpMask;     // channel bitmask of open group run
    int16_t         grpBox[4];   // union PC pixel bounds [x0, y0, x1, y1] of open/closed group run
    int16_t         grpClip[4];  // PC pixel clip [x0, y0, x1, y1] shared by open group run
    int16_t         grpRows[2];  // PC rows [groupTop, 240]
    uint32_t        omegaClearColor;
    uint32_t        omegaClearSeq;
    NxGpuState      omegaState;  // the renderer's state at that clear, which its Bottom continuation is drawn under
    uint32_t        said;        // the sync classes said this battle (nxSaySync), and that battle's generation
    uint32_t        saidGen;
    const void*     unkEntry;    // the last unknown entry under the cameras (NX_WHY_UNKNOWN; its slot is the detail)
    uint32_t        strikeCapacity, strikeRefused;
    bool            strikeScene; // the frame's admitted scene declares a native strike (nxBeginFrame)
#ifndef CTRPORT_M0B_T1
    uint32_t        strikeBodies, strikeFlashes;
#endif
    uint8_t         admSlot;     // the slot of the draw being admitted (NX_SLOT_*, NX_SLOTS other, + 1 a strip run)
    uint8_t         fillMixed;   // the last fill refusal's cause: 0 the caller takes no fill, 1 a mix it cannot split
    uint8_t         glyphPlace;  // a text call's placement, credited once Smalltext took the call (nhGlyphText; 0xFF none)
    uint8_t         glyphNewSet; // nhGlyphMoved appended the last set; only a recorded command can retain it
    uint8_t         glyphIn;     // the current text's admitted corner-put mask
    uint8_t         rbSel;       // the frame's recorder contract, chosen at admission (nxBeginFrame): 1 Fork A's reader
    uint8_t         glyphBaseIn; // union of the recorded base-camera glyphs' corner-put masks in this slice
    uint8_t         sharpPass;   // NX_KEEP_* scope of the single draw being recorded
    uint32_t        sharpLast;   // the open run's last SET, its command + 1 (0: no run open)
    uint32_t        sharpTail;   // cmdN just after the slice's last CLOSE, and that slice: with nothing recorded since,
    uint32_t        sharpGen;    // the next Magic draw goes on with the run
    uint32_t        topoGen;     // bumped on topoSig change (V2 site->place)
    uint32_t        ruleGen;     // legacy: bumped on topoSig OR geomSig change
    uint32_t        placeGen;    // V2: bumped on geomSig change (invalidates only placeMap[32]!)
    uint32_t        lineGen;     // bumped on lineHash change
    uint32_t        custGen;     // bumped on pair.cam change
    uint32_t        sliceGen;    // bumped on every nxFlushNow (invalidates placeMap[].sliceTag)
    uint32_t        fontGen;     // nhTextStateful's verdicts: bumped on view scale / room / applied text or smoothing
    uint32_t        fontKeys;
    uint32_t        fontSmoothing;
    uint32_t        lastLineHash;
    TwoCamCamera    prevCam[TWOCAM_MAX];
    uint32_t        cmdN;
    uint32_t        auxN;
    uint32_t        textN;
    uint32_t        extraCamN;
    uint32_t        customSetN;
    uint32_t        bucketN[NX_BUCKETS_N];
    Renderer*       renderer;
    Bs*             bs;          // the Split whose front table holds this frame's entries
    RendererVtable* inner;
    const uint8_t*  utkState;
    const NxTermFastCtx* termFast;
    RendererVtable  prevTc;      // the cameras' own entries underneath (nxCamTable: every synchronous call goes to these)
    NxTerm          term;        // the slice's admitted renderer entries (NX_TERM_USE), which its slow ops call
    NxGpuState      initState;
    NxGpuState      curState;
    NxTopoSig       topoSig;
    NxGeomSig       geomSig;
    NxStats         stats;
    NxProf*         prof;        // lazy-allocated ONLY when NH_PROF is set
    NxPlaceMap      placeMap[COMPOSE_MAX_PLACEMENTS];
    NxRuleCust      ruleCust[NX_MAX_RULE_CUST];
    NxFontSlot      fontCache[NX_FONT_SLOTS];
    uint32_t        objGen[NX_MAX_OBJS];
    NxObjRule       objRule[NX_MAX_OBJS];
    NxSiteRule      siteRule[NX_MAX_SITE_SLOTS];
    NxTpagFast      tpagFast[NX_TPAG_SLOTS];
    NhAdmitItemSlot admitItem[64];
    NxCmd           cmds[NX_MAX_CMDS];
    uint16_t        buckets[NX_BUCKETS_N][NX_MAX_CMDS];
    float           aux[NX_MAX_AUX];
    char            text[NX_MAX_TEXT];
    TwoCamCamera    extraCams[NX_MAX_EXTRA_CAMS];
    NxCustomSet     customSets[NX_MAX_CUSTOM_SET];
#if defined(CTRPORT_STRIPFRONT)
    ComposeExtendPart reflBuf[TWOCAM_MAX][512]; // single-pass reflect staging (48 KB heap, 0 stack)
#endif
    // Ordinary source-room encounter entry (on as built, as a release ships it: nxEntryOff 0; the lab and -pt forms'
    // compose_neonx_entry = 0 turns it off for an A/B): a per-placement union-of-panel-views cull (nxRectOutsideView)
    // and ordered NX_OP_TILE_RUN recording of the room's unowned tiles (nhTryTileRun), the SOUL and foreground live.
    uint8_t         entryOn;        // 1 on an ordinary generic source-room entry frame with the entry on
    uint8_t         entryCullReady; // 1 if union-of-panel-views box computed cleanly for this frame
    uint8_t         entryCullOk;    // 1 while armed inside view 0 with unrotated plain projection/world
    uint8_t         tileRunOpen;    // 1 while trailing cmds[tileRunCmdIdx] is an open NX_OP_TILE_RUN
    uint8_t         tileRunPlace;   // placement index for seen credit (0xFF if allMask)
    uint8_t         entryPad[3];
    float           entryCull[4];   // conservative whole-frame union of all active panel views [x0,y0,x1,y1]
    uint32_t        entryCullSeq;   // monotonic per-frame seq invalidating entryCullCache on every nhEntryBuildCull
    uint8_t         entryPlaceOk[COMPOSE_MAX_PLACEMENTS];
    float           entryPlaceBox[COMPOSE_MAX_PLACEMENTS][4]; // per-placement world cull box (exact for non-SOUL room objs)
    struct {
        uint32_t seq;
        uint16_t obj;
        uint16_t pad;
        float    box[4];
    } entryCullCache[32];
    uint32_t        tileRunCmdIdx;
    uint32_t        tileRunSeq;
    uint32_t        tileRunSliceGen;
    int32_t         tileRunTpag;
    uint32_t        tileRunColor;
    float           tileRunAlpha;
    // The entry's counts, said by nxReport (lab and -pt forms). Every decline is EXPECTED and changes nothing drawn: a
    // tile that is not taken (tileFall*: room, the buffers; admit, the slot's admission, whose sync the ordinary path
    // says; scope, not an unowned tile or more than one camera per panel; rule, no plain placement rule yet) goes to
    // nxDrawSpritePart's ordinary path. A refused cull (cullRefWhy: 1 the frame, 2 a piece, 4 no union, 8 the
    // view) keeps the cameras' own answer, nothing dropped.
    struct {
        uint64_t framesOpp, framesOn;
        uint64_t cullOpp, cullDrop, cullKeep, cullRefuse;
        uint64_t tileOpp, tileRuns, tileTiles;
        uint64_t tileFallRoom, tileFallAdmit, tileFallScope, tileFallRule;
        uint32_t cullRefWhy;
#if defined(M0B_TC_ID) && !defined(CTRPORT_M0B_T1)
        uint64_t idAsked, idTaken; // the identity's frames (nxIdAsk, nxBeginFrame): asked, and owned (the rest refused)
#endif
    } entryStats;
    // Fork A: VRAM Slice-2 logical-prefix readback state (compose_neonx_readback)
    uint8_t         rbFrame;             // 1: Draw-time observer frame admitted under Fork A
    uint8_t         logicalArmed;        // 1: declared reader live this frame -> maintain Slice 2
    uint8_t         logicalCleared;      // 1: actual application_surface clear seen this frame
    uint8_t         logicalMaterialized; // 1: Slice 2 holds committed logical prefix through last flush
    uint8_t         logicalSkipDirty;    // 1: at least one bit set in logicalSkip[]
    uint8_t         logicalFault;        // 0=ok, else NX_REPLAY_* mid-Draw fault (fail closed on read)
    uint8_t         rbForcedDone;        // mode==2 forced mid-Draw fault control fired
    uint8_t         rbReaderN;           // cached declared Draw-time reader object IDs for this interval
    uint32_t        logicalClearColor;
    float           logicalClearAlpha;
    uint32_t        rbObsGen;
    const void*     rbObsIv;
    uint16_t        rbReaders[COMPOSE_MAX_OBSERVERS];
    uint8_t         logicalSkip[(NX_MAX_CMDS + 7u) / 8u]; // 256 B: Split-only cmds skipped on Slice 2
    NxCapturedSprite captured[4];        // sprites captured from Slice 2 this frame (for NX_STRIPS_SURFACE)
    uint8_t         capturedN;
    uint8_t         rbSaidRefuse;
    uint8_t         rbSaidFault;
    uint8_t         rbPad;
    uint32_t        rbFrames;
    uint32_t        rbReaderFrames;
    uint32_t        rbReads;
    uint32_t        rbSlice2Ok;
    uint32_t        rbSlice2Refused;
    uint32_t        rbSyncDual;
    uint32_t        rbStrips;
    uint32_t        rbStripRows;
    uint32_t        rbUtkCalls;
    uint32_t        rbFaults;
    uint16_t        retire[NX_RETIRE_MAX]; // the slice's marked G95 skull heads, ascending (nxRetireMark; NxReplayArgs.retire)
    uint32_t        retireN;
} NxState;

static NxState* nxState __attribute__((section(".bss.neonx"))) = nullptr;
// The readback route's selection (logical prefix, compose_neonx_readback). Built on, as a release ships
// it (the release form reads no lab key: ctr_m0b.inc, "Lab keys in a release"); the lab and -pt forms' key sets 0 (off,
// stock everywhere), 1 (on) or 2 (on, plus the forced mid-Draw fault control). It is read where the route admits a
// frame (nxTakesObservers, nxBeginFrame) and by the heat handback (ctr_m0b.inc). Only a Split camera frame reaches
// either (m0bTcFrame), so Original never does. G47 takes the route with the PC's tile seam (nhReplaySprMulti's
// lattice decline: a nearest draw over several tiles at a scale off whole texels).
enum { NX_RB_OFF = 0u, NX_RB_ON = 1u, NX_RB_FORCED = 2u };
static uint8_t nxReadbackMode __attribute__((section(".data.neonx"))) = NX_RB_ON;
// screenread's text: Smalltext's text laid out once at its Draw on a reader frame
// too (nhTextWay), and a plain answer moved or clipped on one camera laid out once under that camera (nhGlyphMoved).
// Built on, as a release ships it (the release form reads no lab key: there it is a constant); the lab and -pt forms'
// compose_screenread sets 0 (off: both are the cameras' own call, as before), 1 (on) or 2 (the refusal control: each
// such candidate refused at its decision, before any layout or credit, so the cameras' own ordered call takes it).
enum { NX_SR_OFF = 0u, NX_SR_ON = 1u, NX_SR_REFUSE = 2u };
#ifndef CTRPORT_M0B_T1
static uint8_t nxSrMode __attribute__((section(".data.neonx"))) = NX_SR_ON;
#else
#define nxSrMode NX_SR_ON
#endif
// The Asriel port's parts turned off (NH_ASR_*, ctr_neonx.h): 0, every part on, as a release ships it (the release
// form never reads the key: ctr_m0b.inc, "Lab keys in a release"). The lab and -pt forms' nxAsrIniSet sets it.
uint32_t CtrAsr_spikeOff __attribute__((section(".bss.neonx")));
#ifndef CTRPORT_M0B_T1 // the lab and -pt forms' counts (a release counts none)
uint32_t CtrAsr_origStats[5] __attribute__((section(".bss.neonx")));
static NxAsrStats nxAsrStats __attribute__((section(".bss.neonx")));
#define NX_ASR_COUNT(field) (nxAsrStats.field++)
// The writer's glyphs (nxDrawText): joined to the line before, a bitmap space dropped, a first corner answered by its
// row (nhResolveOther). Reported per room and group (nxReport, neonx-text).
static struct { uint32_t joined, spaces, corners; } nxTextStats __attribute__((section(".bss.neonx")));
#define NX_TEXT_COUNT(field) (nxTextStats.field++)
// screenread's text (nxSrMode): moved answers and reader frames' text laid out once, a reader frame's culled text synced
// into the logical image, candidates refused (the cameras' own call). Reported per room and group (nxReport, neonx-sr).
static struct { uint32_t moved, armed, culled, refused; } nxSrStats __attribute__((section(".bss.neonx")));
#define NX_SR_COUNT(field) (nxSrStats.field++)
// Magic: Crisp's recorded draws (nhSharpBegin): runs are closes less joined.
static struct { uint32_t draws, sets, empty, closes, joined, declined; } nxSharpStats __attribute__((section(".bss.neonx")));
#define NX_SHARP_COUNT(field) (nxSharpStats.field++)
#else
#define NX_SHARP_COUNT(field) ((void) 0)
#define nxMagicKeep 1u
#define NX_ASR_COUNT(field) ((void) 0)
#define NX_TEXT_COUNT(field) ((void) 0)
#define NX_SR_COUNT(field) ((void) 0)
#endif
#ifndef CTRPORT_M0B_T1
static bool nxOmegaRepeatOff;

// magic_keep (lab): 0 a Magic: Crisp sprite or part is the cameras' own (a control row's arm); 2 every answer a terminal
// slot gives is asked again and compared (never a timing row).
static uint8_t nxMagicKeep = 1u;
static struct { uint32_t asked, wrong; } nxMagicAsked;

static NX_M0B_COLD bool nxMagicKeepSet(int p) {
    if (p < 0 || p > 2) return false;
    nxMagicKeep = (uint8_t) p;
    logInfo("neonx: magic_keep = %d\n", p);
    return true;
}

static NX_M0B_COLD bool nxOmegaRepeatSet(int p) {
    if (p != 0 && p != 1) return false;
    nxOmegaRepeatOff = p == 0;
    logInfo("neonx: omega_repeat_record = %d\n", p);
    return true;
}
#endif
// One of Omega's authored Book words (the word bullet's own draw of its text) in a frame m0bOmegaFxWrap armed
// (ctr_m0b.inc; `nxBookWord`: the word's object, index + 1; 0 unarmed, which every frame's start sets again in
// m0bViews), recorded as one plain admitted command (`tag` a camera mask: no fade split, group, cull or refusal) by the
// call's own drawing instance (m0bTcInst). NX_TEXT_BOOK sends the command's real Top cameras to the stock text layout
// inside the fast batch (nhBookTop, ctr_neonx_render.inc); any other command, copy or camera records and replays as before.
static int32_t nxBookWord __attribute__((section(".bss.neonx")));
#define M0B_BOOK_ARM(object) (nxBookWord = (object))
#define M0B_BOOK_RESET() M0B_BOOK_ARM(0)
NX_M0B_INL uint8_t nxTextMark(const M0bTcDraw* q, uint8_t tag) {
    if (__builtin_expect(nxBookWord <= 0, 1) || tag >= 0xFBu) return 0u;
    const Instance* inst = m0bTcInst(q);
    if (inst == nullptr || inst->objectIndex + 1 != nxBookWord) return 0u;
    return (uint8_t) NX_TEXT_BOOK;
}
static uint8_t  nxEntryOff __attribute__((section(".bss.neonx"))); // 0 as built: the entry on (nxEntrySet, lab and -pt)
static uint8_t  nxEntryGenOk __attribute__((section(".bss.neonx")));
static uint32_t nxEntryGen __attribute__((section(".bss.neonx")));
static int32_t  nxEntryRoom __attribute__((section(".bss.neonx")));
static int32_t  nxEntryGroup __attribute__((section(".bss.neonx")));

static NX_M0B_COLD __attribute__((unused)) void nxEntryNoteAdmit(const M0b* m, bool isGenericEntry) {
    if (isGenericEntry && m != nullptr) {
        nxEntryGenOk = 1u;
        nxEntryGen = m->battle.gen;
        nxEntryRoom = m->battle.room;
        nxEntryGroup = m->battle.group;
    } else {
        nxEntryGenOk = 0u;
    }
}

static NX_M0B_COLD bool nhEntryPieceUnion(const ComposeFrame* f, const ComposePiece* p, uint16_t rep,
                                          bool fillWide, float* uX0, float* uY0, float* uX1, float* uY1) {
    if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) return true;
    if (p->op == COMPOSE_OP_FILL) {
        if (fillWide) {
            *uX0 = -1.0e30f; *uY0 = -1.0e30f; *uX1 = 1.0e30f; *uY1 = 1.0e30f;
        } else {
            if (f->viewX < *uX0) *uX0 = f->viewX;
            if (f->viewR > *uX1) *uX1 = f->viewR;
            if (f->viewY < *uY0) *uY0 = f->viewY;
            if (f->viewB > *uY1) *uY1 = f->viewB;
        }
        return true;
    }
    if (p->op != COMPOSE_OP_TRANSLATE || p->panel >= COMPOSE_PANELS ||
        (p->flags & (COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_SEAM_MIRROR)) != 0u || rep != 0u) {
        return false;
    }
    int32_t pw = (p->panel == COMPOSE_PANEL_BOTTOM) ? 320 : 400;
    int32_t cx0 = p->clipRect.x0 > 0 ? p->clipRect.x0 : 0;
    int32_t cy0 = p->clipRect.y0 > 0 ? p->clipRect.y0 : 0;
    int32_t cx1 = p->clipRect.x1 < pw ? p->clipRect.x1 : pw;
    int32_t cy1 = p->clipRect.y1 < 240 ? p->clipRect.y1 : 240;
    if (cx0 >= cx1 || cy0 >= cy1) return true;
    float wx0 = f->viewX + ((float) cx0 - p->dx) * f->cx;
    float wx1 = f->viewX + ((float) cx1 - p->dx) * f->cx;
    float wy0 = f->viewY + ((float) cy0 - p->dy) * f->cy;
    float wy1 = f->viewY + ((float) cy1 - p->dy) * f->cy;
    if (wx0 < *uX0) *uX0 = wx0;
    if (wx1 > *uX1) *uX1 = wx1;
    if (wy0 < *uY0) *uY0 = wy0;
    if (wy1 > *uY1) *uY1 = wy1;
    return true;
}

static NX_M0B_COLD void nhEntryBuildCull(NxState* nx, const M0b* m, const M0bTc* t) {
    nx->entryCullReady = 0u;
    const ComposeFrame* f = &m->frame;
    uint32_t fpFlags = 0u;
    (void) Compose_framePlaces(f, &fpFlags);
    if (!(f->cx > 0.0f && f->cy > 0.0f) || f->pieceCount == 0u || f->pieceCount > COMPOSE_MAX_FRAME_PIECES ||
        f->placementCount == 0u || f->placementCount > COMPOSE_MAX_PLACEMENTS ||
        (fpFlags & (COMPOSE_PLACES_TWO_ENDPOINT_ON | COMPOSE_PLACES_EXTEND)) != 0u
#if defined(M0B_CODE)
        || m->extendAny
#endif
    ) {
        nx->entryStats.cullRefuse++;
        nx->entryStats.cullRefWhy |= 1u;
        return;
    }
    float vw = f->viewR - f->viewX;
    float mx = 4.0f * f->cx + (vw > 0.0f ? 0.10f * vw : 0.0f);
    float my = 4.0f * f->cy;
    float uX0 = 1.0e30f, uY0 = 1.0e30f, uX1 = -1.0e30f, uY1 = -1.0e30f;
    for (uint32_t i = 0; i < f->pieceCount; i++) {
        if (!nhEntryPieceUnion(f, &f->pieces[i], f->pieceRepeat[i], false, &uX0, &uY0, &uX1, &uY1)) {
            nx->entryStats.cullRefuse++;
            nx->entryStats.cullRefWhy |= 2u;
            return;
        }
    }
    uint32_t cn = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    for (uint32_t i = 0; i < cn; i++) {
        const TwoCamCamera* c = &t->pair.cam[i];
        if (!c->on) continue;
        int32_t pw = (c->panel == TWOCAM_PANEL_BOTTOM) ? 320 : 400;
        int32_t cx0 = c->clip[0] > 0 ? c->clip[0] : 0;
        int32_t cy0 = c->clip[1] > 0 ? c->clip[1] : 0;
        int32_t cx1 = c->clip[2] < pw ? c->clip[2] : pw;
        int32_t cy1 = c->clip[3] < 240 ? c->clip[3] : 240;
        if (cx0 >= cx1 || cy0 >= cy1) continue;
        float wx0 = f->viewX + (float) (cx0 - c->dx) * f->cx;
        float wx1 = f->viewX + (float) (cx1 - c->dx) * f->cx;
        float wy0 = f->viewY + (float) (cy0 - c->dy) * f->cy;
        float wy1 = f->viewY + (float) (cy1 - c->dy) * f->cy;
        if (wx0 < uX0) uX0 = wx0;
        if (wx1 > uX1) uX1 = wx1;
        if (wy0 < uY0) uY0 = wy0;
        if (wy1 > uY1) uY1 = wy1;
    }
    if (!(uX0 < uX1 && uY0 < uY1)) {
        nx->entryStats.cullRefuse++;
        nx->entryStats.cullRefWhy |= 4u;
        return;
    }
    nx->entryCull[0] = uX0 - mx;
    nx->entryCull[1] = uY0 - my;
    nx->entryCull[2] = uX1 + mx;
    nx->entryCull[3] = uY1 + my;
    // Per-placement exact world cull boxes so room objects (e.g. placement 0) are not widened by the flying SOUL's placement.
    for (uint32_t pi = 0; pi < f->placementCount; pi++) {
        nx->entryPlaceOk[pi] = 0u;
        const ComposePlacement* pl = &f->placements[pi];
        if ((uint32_t) pl->first + (uint32_t) pl->count > (uint32_t) f->pieceCount) continue;
        float pX0 = 1.0e30f, pY0 = 1.0e30f, pX1 = -1.0e30f, pY1 = -1.0e30f;
        bool pok = true;
        for (uint32_t k = 0; k < pl->count; k++) {
            uint32_t idx = (uint32_t) pl->first + k;
            if (!nhEntryPieceUnion(f, &f->pieces[idx], f->pieceRepeat[idx], true, &pX0, &pY0, &pX1, &pY1)) {
                pok = false;
                break;
            }
        }
        if (pok) {
            if (pX0 < pX1 && pY0 < pY1) {
                nx->entryPlaceBox[pi][0] = pX0 > -0.5e30f ? pX0 - mx : -1.0e30f;
                nx->entryPlaceBox[pi][1] = pY0 > -0.5e30f ? pY0 - my : -1.0e30f;
                nx->entryPlaceBox[pi][2] = pX1 <  0.5e30f ? pX1 + mx :  1.0e30f;
                nx->entryPlaceBox[pi][3] = pY1 <  0.5e30f ? pY1 + my :  1.0e30f;
            } else {
                nx->entryPlaceBox[pi][0] = 1.0e30f;
                nx->entryPlaceBox[pi][1] = 1.0e30f;
                nx->entryPlaceBox[pi][2] = -1.0e30f;
                nx->entryPlaceBox[pi][3] = -1.0e30f;
            }
            nx->entryPlaceOk[pi] = 1u;
        }
    }
    nx->entryCullSeq++;
    if (nx->entryCullSeq == 0u) {
        memset(nx->entryCullCache, 0, sizeof(nx->entryCullCache));
        nx->entryCullSeq = 1u;
    }
    nx->entryCullReady = 1u;
}

NX_M0B_INL float nxU32ToF(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
NX_M0B_INL float nxI32ToF(int32_t i)  { float f; memcpy(&f, &i, 4); return f; }

// The state's first use (a Split camera frame) allocates it. Without the memory the frames stay the cameras' stock
// path, said once (nxSayNoState, at the file's end: no silent fallback).
static void nxSayNoState(void);
static NX_M0B_COLD NxState* nxEnsure(void) {
    if (nxState == nullptr) {
        nxState = (NxState*) calloc(1, sizeof(NxState));
        if (nxState == nullptr) nxSayNoState();
        else {
            for (uint32_t i = 0; i < NX_TPAG_SLOTS; i++) nxState->tpagFast[i].tpag = -1;
            nxState->utkState = CtrNeonX_utkStatePtr();
            nxState->termFast = nullptr;
        }
    }
    return nxState;
}

static NX_M0B_COLD uint32_t nhPmuRead(PerfCounterRegister reg) {
    u64 v = 0;
    if (R_FAILED(svcControlPerformanceCounter(&v, PERFCOUNTEROP_GET_VALUE, reg, 0))) return 0u;
    return (uint32_t) v;
}

static NX_M0B_COLD NxProf* nhProfEnsure(NxState* nx, uint32_t mask) {
    if ((mask & NH_PROF) == 0) return nullptr;
    if (nx->prof == nullptr) {
        nx->prof = (NxProf*) calloc(1, sizeof(NxProf));
        if (nx->prof == nullptr) return nullptr;
    }
    NxProf* p = nx->prof;
    uint8_t want0 = (mask & NH_PROF_L1D) ? 11u : (uint8_t) PERFCOUNTEREVT_CORE_INST_EXECUTED;
    uint8_t want1 = (mask & NH_PROF_L1D) ? 13u : (uint8_t) PERFCOUNTEREVT_CORE_INST_CACHE_MISS;
    if (p->pmuActive == 0 || (p->pmuActive == 1 && (p->ev0 != want0 || p->ev1 != want1))) {
        s64 emu = 0, luma = 0;
        bool isEmu = R_SUCCEEDED(svcGetSystemInfo(&emu, 0x20000, 0)) && emu != 0;
        if (isEmu || R_FAILED(svcGetSystemInfo(&luma, 0x10000, 0))) {
            p->pmuActive = -1;
        } else {
            u64 res = 0;
            if (R_SUCCEEDED(svcControlPerformanceCounter(&res, PERFCOUNTEROP_ENABLE, 0, 0))) {
                svcControlPerformanceCounter(&res, PERFCOUNTEROP_SET_EVENT, PERFCOUNTERREG_CORE_COUNT_REG_0, want0);
                svcControlPerformanceCounter(&res, PERFCOUNTEROP_SET_EVENT, PERFCOUNTERREG_CORE_COUNT_REG_1, want1);
                p->ev0 = want0; p->ev1 = want1; p->pmuActive = 1;
            } else {
                p->pmuActive = -1;
            }
        }
    }
    return p;
}

NX_M0B_INL uint16_t nhCurObj(const Renderer* r) {
    if (r == nullptr || r->runner == nullptr || r->runner->vmContext == nullptr) return 0xFFFFu;
    const Instance* inst = r->runner->vmContext->currentInstance;
    if (inst == nullptr || inst->objectIndex < 0 || inst->objectIndex >= NX_MAX_OBJS) return 0xFFFFu;
    return (uint16_t) inst->objectIndex;
}

NX_M0B_INL void nxMarkSeen(M0bTc* t, uint8_t place, uint32_t count) {
    if (place < COMPOSE_MAX_PLACEMENTS) {
        t->seenAdd[place] = (uint16_t) (t->seenAdd[place] + count);
        t->seenDirty = 1;
    }
}

// ---[ The draw-admission contract ]---
// Every draw path (sprite, part, the run, the batch, held replay, strips) asks nxAdmit* under the draw's real owner
// and phase before anything is recorded or asked: the cameras' own entry for the slot must be their stock one (or a
// client that does not claim the draw), and the chain under the cameras must reach the renderer's own entry through
// hooks that hand the draw on unchanged, with nothing in that entry acting on what a replay cannot give it
// (CtrNeonX_terminal). Then the placement is asked ahead (the spec counts nothing) and every refusal comes before
// any side effect; a draw is credited (seen, latch, rule) once, when it is recorded. Otherwise nxSync drains the
// recorded work and the caller makes the cameras' own call, once, with the reason counted and said (nxSaySync).
enum {
    NX_WHY_CAP, NX_WHY_ROUTE, NX_WHY_EXTEND, NX_WHY_FADE, NX_WHY_EXC, NX_WHY_SURF, NX_WHY_PRIM, NX_WHY_TILED, // (as before)
    NX_WHY_CAMHOOK,  // the cameras' own entry for the slot is a client's (detail 1: the G92 swipe claims it) or unknown (2)
    NX_WHY_HOOK,     // a hook under the cameras acts on the draw (detail 1 smalltext sprite, 2 boxedge, 3 pixgrid, 4 stateful text)
    NX_WHY_OWNER,    // the renderer's entry acts on its call's owner or mode (detail: NX_TERM_*)
    NX_WHY_FILL,     // a cover fill the caller cannot record
    NX_WHY_REPEAT,   // a repeat_once placement: the cameras draw its authored copies
    NX_WHY_UNKNOWN,  // UNEXPECTED: an entry under the cameras that is neither a known hook nor the renderer's own
    NX_WHY_TERM,     // a drain only: the renderer's entry for a slot changed within a slice
    NX_WHY_STRIPS,   // a strip run the recorder cannot take whole (its placement or room): the cameras' run
    NX_WHY_COUNT,
    NX_ADMIT = 0xFFu, // nxAdmit*: no reason, the draw may be recorded
};
// NX_ALLOW_GLYPHS (nxDrawText's and nxDrawTextColorImpl's Smalltext calls, nhGlyphText): the composer's plain answer
// alone, under cameras whose puts are the stock set's, and its placement credited by nhGlyphText (nx->glyphPlace).
enum { NX_ALLOW_FILL = 1u, NX_ALLOW_FADE = 4u, NX_ALLOW_GLYPHS = 8u, NX_STRIKE_FLASH_RECT = 16u, NX_ADMIT_PLAIN_ONLY = 32u, NX_ASKED = 64u, NX_ALLOW_VINE_CRISP = 128u };
_Static_assert(NX_WHY_COUNT <= sizeof(((NxStats*) 0)->syncWhy) / sizeof(uint32_t), "syncWhy holds every class");
_Static_assert(NX_WHY_COUNT - NX_WHY_CAMHOOK <= 8 && NX_SLOTS + 2 <= 6, "syncDetail/syncSlot hold every class and slot");

// The hooks the renderer's sprite table can have in front of its own entry (z_smartcompact.c's fold reads the same
// symbols, each file's own statics set by its assembler; ctr_renderer.c's Boxedge_refs is the renderer's own table).
typedef void (*NxSpriteFn)(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
extern RendererVtable* CtrSc_stPrev;
extern int32_t CtrSc_stKr;
extern bool CtrSc_stSoulOn;
extern uint8_t* CtrSc_stSoulMap;
extern uint32_t CtrSc_stSoulMapCount;
extern int32_t CtrSc_stCardTpag[2];
extern uint32_t CtrSc_stKeys;
#include "ctr_crispart.h"
extern NxSpriteFn CtrSc_boxedgeSaved;
extern const RendererVtable* CtrSc_pixgridInner;
extern int32_t CtrSc_pixgridSlot[3];
extern const void* const Boxedge_refs[1];
void CtrSc_stDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
void CtrSc_boxedgeDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
bool CtrM0b_boxedgeBorder(Renderer* renderer, int32_t item); // (ctr_boxedge.c: the fitter's own no-op item)
bool CtrNeonX_boxedgeLeaves(Renderer* renderer, int32_t item, float ox, float oy, float xs, float ys); // (ctr_neonx_render.inc)
void CtrSc_pixgridDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
void CtrSmartcompact_drawSprite(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
// The fine runs' watch and the entry it saved (ctr_neonx_render.inc; nullptr where the build has no fine runs).
extern const void* const CtrNeonX_fbrWatch;
extern NxSpriteFn const* const CtrNeonX_fbrSaved;
// The border's part entries and the entry each stands in for ({fbrPart, bpDrawSpritePart}, {fbrPartE,
// e5xDrawSpritePart}; ctr_neonx_render.inc; nullptr where the build has no fine runs).
extern const void* const CtrNeonX_fbrParts[2][2];
#ifdef M0B_SWIPE
// The camera slot's scoped clients. A swipe keeps its placement bracket; a tear changes just its input alpha.
static void m0bSpriteClientCam(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
static int32_t m0bSpriteClientClaim(Renderer*, const Instance*, int32_t, float, float, float, float, bool);
#endif
// The cameras' stock sprite entry, as the camera frame installs it (a build whose camera slot names another entry
// defines M0B_TC_SPRITE_ENTRY).
#ifdef M0B_TC_SPRITE_ENTRY
#define NX_CAM_SPRITE M0B_TC_SPRITE_ENTRY
#else
#define NX_CAM_SPRITE m0bTcDrawSprite
#endif

static void nxSaySync(NxState* nx, uint32_t why, uint32_t detail);
static void nxFlushNow(NxState* nx, bool isSync, uint32_t syncWhy);
static void nxFlushNowEx(NxState* nx, bool isSync, uint32_t syncWhy, bool syncLogical);
static NX_M0B_COLD bool nhSharpBegin(NxState* nx, Renderer* r, int32_t item);
static NX_M0B_COLD void nhSharpEnd(NxState* nx);
static NX_M0B_COLD void nxDrawSprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy,
                                     float xs, float ys, float ang, uint32_t color, float alpha);
static NX_M0B_CODE void nxDrawSpritePlain(Renderer* r, int32_t tpag, float x, float y, float ox, float oy,
                                          float xs, float ys, float ang, uint32_t color, float alpha);
static NX_M0B_COLD void nxDrawSpritePart(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                                         float x, float y, float xs, float ys, float ang, float px, float py,
                                         uint32_t color, float alpha);
static NX_M0B_COLD void nxDrawSpritePartPlain(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                                              float x, float y, float xs, float ys, float ang, float px, float py,
                                              uint32_t color, float alpha);
static void nxSayRbRefuse(NxState* nx, const M0b* m, uint32_t why);
static void nxSayRbFault(NxState* nx, const M0b* m, uint32_t why);

// The frame's recorder contract is chosen once, where the frame is admitted (nxBeginFrame): rbSel is the frame's
// logicalArmed there, and it picks the entries the frame installs (NX_FRONT) and the helpers they call. The draw entries
// that run on every frame (sprite, part, line) and their emitters are each one body compiled twice. The reader form
// (rb true, the plain name) keeps every Fork A check at run time, so it is right on any frame, and every other caller
// uses it. The ordinary form (rb false, the name ...Plain) carries no reader state, reserve or logical copy: an
// ordinary frame (rbSel 0, no reader armed at admission) keeps logicalArmed, capturedN and logicalSkipDirty 0 until
// its end, so it is that frame's exact answer. The two room primitives (nxRoomFor, nxAdmitOther) take the reader's
// reserve in their request.
#define NX_RB_ARMED(rb, nx)    ((rb) && (nx)->logicalArmed != 0u)
#define NX_RB_CAPTURED(rb, nx) ((rb) ? (uint32_t) (nx)->capturedN : 0u)
#define NX_RB_RESERVE(rb, nx)  (NX_RB_ARMED(rb, nx) ? 2u : 0u) // (room for a draw's logical copy past its own copies)
#define NX_ROOM_CMDS(rb, nx, draws) ((uint32_t) (draws) * (TWOCAM_MAX + 1u) + NX_RB_RESERVE(rb, nx))
#define NX_RB_PICK(nx, fn)     ((nx)->rbSel != 0u ? fn : fn##Plain)

enum { NX_KEEP_SHARP = 1u, NX_KEEP_ART };
// Until the current Sharp draw completes (or syncs to stock), leave room for its state close.
#define NX_SHARP_RESERVE(nx) ((uint32_t) ((nx)->sharpLast != 0u))

NX_M0B_INL void nxMarkLogicalSkip(NxState* nx, uint32_t ci) {
    if (__builtin_expect(nx->logicalArmed != 0u, 0)) {
        nx->logicalSkip[ci >> 3] |= (uint8_t) (1u << (ci & 7u));
        nx->logicalSkipDirty = 1u;
    }
}

NX_M0B_INL bool nxLogicalSkipIsSet(const NxState* nx, uint32_t ci) {
    return nx->logicalSkipDirty != 0u && ((nx->logicalSkip[ci >> 3] >> (ci & 7u)) & 1u) != 0u;
}

static NX_M0B_COLD void nxLogicalMirrorFail(NxState* nx, uint32_t why) {
    if (nx->logicalFault == 0u) nx->logicalFault = (uint8_t) (why != NX_REPLAY_OK ? why : NX_REPLAY_PUT);
}

static NX_M0B_COLD void nxRbFailClosed(NxState* nx, Renderer* r, M0b* m, M0bTc* t, uint32_t why) {
    nxSayRbFault(nx, m, why);
    if (m != nullptr) m0bRefuse(m, r, nullptr, M0B_CAPTURE_REFUSED, 0u);
    if (t != nullptr) m0bTcFall(t, M0B_TC_FALL_OBSERVERS, why);
}

static NX_M0B_COLD const NxCapturedSprite* nxFindCapturedByTpag(const NxState* nx, int32_t tpag) {
    for (uint32_t i = 0; i < nx->capturedN; i++) {
        if (nx->captured[i].tpag == tpag) return &nx->captured[i];
    }
    return nullptr;
}

static NX_M0B_COLD int32_t nxFindCapturedBySprite(const NxState* nx, int32_t spriteId) {
    for (uint32_t i = 0; i < nx->capturedN; i++) {
        if (nx->captured[i].spriteId == spriteId) return (int32_t) i;
    }
    return -1;
}

static NX_M0B_COLD int32_t nxFindCapturedBySurface(const NxState* nx, int32_t surfaceId) {
    for (uint32_t i = 0; i < nx->capturedN; i++) {
        if (nx->captured[i].surfaceId == surfaceId) return (int32_t) i;
    }
    return -1;
}

static NX_M0B_COLD void nxRecordCaptured(NxState* nx, const NxCapturedSprite* cap) {
    if (cap == nullptr || cap->spriteId < 0 || cap->tpag < 0) return;
    for (uint32_t i = 0; i < nx->capturedN; i++) {
        if (nx->captured[i].spriteId == cap->spriteId || nx->captured[i].tpag == cap->tpag) {
            nx->captured[i] = *cap;
            return;
        }
    }
    if (nx->capturedN < 4u) {
        nx->captured[nx->capturedN++] = *cap;
    } else {
        nx->captured[0] = nx->captured[1];
        nx->captured[1] = nx->captured[2];
        nx->captured[2] = nx->captured[3];
        nx->captured[3] = *cap;
    }
}

static NX_M0B_COLD void nxDropCapturedAt(NxState* nx, int32_t idx) {
    if (idx < 0 || (uint32_t) idx >= nx->capturedN) return;
    for (uint32_t i = (uint32_t) idx; i + 1u < nx->capturedN; i++) nx->captured[i] = nx->captured[i + 1u];
    nx->capturedN--;
}

static NX_M0B_COLD void nxRbAddReader(NxState* nx, uint16_t obj) {
    for (uint32_t k = 0; k < nx->rbReaderN; k++) {
        if (nx->rbReaders[k] == obj) return;
    }
    if (nx->rbReaderN < COMPOSE_MAX_OBSERVERS) nx->rbReaders[nx->rbReaderN++] = obj;
}

static NX_M0B_COLD void nxRbEnsureReaders(NxState* nx, const M0b* m, const Renderer* r) {
    const ComposeFrame* f = &m->frame;
    if (nx->rbObsGen == m->battle.gen && nx->rbObsIv == (const void*) f->interval) return;
    nx->rbObsGen = m->battle.gen;
    nx->rbObsIv = (const void*) f->interval;
    nx->rbReaderN = 0u;
    uint32_t rr = Compose_runtimeReader(f);
    if (rr != COMPOSE_NO_OBJECT && rr < COMPOSE_MAX_OBJECTS) nxRbAddReader(nx, (uint16_t) rr);
    const DataWin* dw = r != nullptr ? r->dataWin : nullptr;
    uint32_t objCount = (dw != nullptr && dw->objt.count > 0u) ? dw->objt.count : 0u;
    if (objCount > COMPOSE_MAX_OBJECTS) objCount = COMPOSE_MAX_OBJECTS;
    for (uint32_t i = 0; i < f->observerCount && i < COMPOSE_MAX_OBSERVERS; i++) {
        if (Compose_observerAtStep(f, i)) continue;
        if (f->observerRows[i][0] >= f->observerRows[i][1]) continue;
        ComposeRect probe = { 0, (int16_t) f->observerRows[i][0], 1, (int16_t) (f->observerRows[i][0] + 1u) };
        for (uint32_t obj = 0; obj < objCount; obj++) {
            uint32_t found = Compose_findObserver(f, obj, &probe);
            if (found != COMPOSE_OBSERVER_UNDECLARED) nxRbAddReader(nx, (uint16_t) obj);
        }
    }
}

#define NX_LOGICAL_MIRROR(nx, r, callExpr)                                                                        \
    do {                                                                                                          \
        if (__builtin_expect((nx)->logicalArmed != 0u && (nx)->logicalCleared != 0u &&                            \
                             (nx)->logicalFault == 0u && !(nx)->inFlush && (nx)->onApp != 0u &&                   \
                             CtrRenderer_bsAppBound((r)), 0)) {                                                   \
            NxLogicalMirrorSave nxMs_;                                                                            \
            uint32_t nxMw_ = NX_REPLAY_OK;                                                                        \
            if (CtrNeonX_logicalMirrorBegin((r), (nx)->inner, (nx)->logicalMaterialized == 0u,                    \
                                            (nx)->logicalClearColor, (nx)->logicalClearAlpha, &nxMs_, &nxMw_)) {  \
                (nx)->inFlush = 1u;                                                                               \
                (callExpr);                                                                                       \
                (nx)->inFlush = 0u;                                                                               \
                CtrNeonX_logicalMirrorEnd((r), &nxMs_);                                                           \
                (nx)->logicalMaterialized = 1u;                                                                   \
                (nx)->rbSyncDual++;                                                                               \
            } else {                                                                                              \
                nxLogicalMirrorFail((nx), nxMw_);                                                                 \
            }                                                                                                     \
        }                                                                                                         \
    } while (0)
// (a body compiled in both forms: the ordinary form mirrors nothing)
#define NX_LOGICAL_MIRROR_RB(rb, nx, r, callExpr) do { if (rb) NX_LOGICAL_MIRROR(nx, r, callExpr); } while (0)

// The synchronous side of the contract: the work recorded so far drains (so the cameras' call that follows lands after
// it, in order), and the reason is counted and said. The caller then makes the cameras' own call, once.
static NX_M0B_COLD void nxSync(NxState* nx, uint32_t why, uint32_t detail) {
    if (why == NX_WHY_OWNER && detail > NX_TERM_BONE_SNAP) detail = NX_TERM_MAGIC; // (a refused Magic draw, one class)
    nx->stats.syncFlushes++;
    nx->stats.syncWhy[why]++;
    if (why >= NX_WHY_CAMHOOK) { // the admission's classes, by detail and by the draw's slot (nxReportSyncs)
        nx->stats.syncDetail[why - NX_WHY_CAMHOOK][detail < 8u ? detail : 7u]++;
        nx->stats.syncSlot[why - NX_WHY_CAMHOOK][nx->admSlot]++;
        if (nx->cmdN != 0 || nx->grpOpen != 0u) nx->stats.syncDrained[why - NX_WHY_CAMHOOK]++;
    }
    if ((nx->said >> why & 1u) == 0) nxSaySync(nx, why, detail);
    if (nx->prof != nullptr) nx->prof->fSyncs++;
    nxFlushNow(nx, false, 0);
}

// At view entry or after a synchronous call, nothing is pending in the recorder. Stock may still own an open group.
// Keep stock in charge until its normal draw boundary closes it; only then read the actual target and GPU state
// for the next slice and the setters' and getters' shadow (M4, M6).
static NX_M0B_COLD void nxAfterSync(NxState* nx, Renderer* r) {
    if (!nx->active || !nx->inView || nx->inFlush || nx->cmdN != 0) return;
    nx->onApp = CtrNeonX_recordReady(r) ? 1u : 0u;
    if (nx->onApp) {
        CtrNeonX_captureState(r, &nx->initState);
        nx->curState = nx->initState;
    }
}

// Room for a draw's commands, auxiliary floats and text, for its custom camera sets (one of up to TWOCAM_MAX cameras,
// or a fade split's one a camera) and, while a group run is open, for the run's closing copies (nhCloseGroupRun),
// made before anything is asked: a drain when they don't fit (order-safe), so that no refusal can come after a side
// effect. False only when the request is larger than the empty buffers, the caller's NX_WHY_CAP sync. A reader frame's
// request includes its logical copy's room (NX_RB_RESERVE).
static NX_M0B_CODE bool nxRoomFor(NxState* nx, uint32_t needCmd, uint32_t needAux, uint32_t needText) {
    uint32_t gres = nx->grpOpen ? (uint32_t) COMPOSE_MAX_GROUP : 0u;
    if (__builtin_expect(nx->cmdN + needCmd + gres <= NX_MAX_CMDS && nx->auxN + needAux <= NX_MAX_AUX &&
                         nx->textN + needText <= NX_MAX_TEXT && nx->customSetN + TWOCAM_MAX + gres <= NX_MAX_CUSTOM_SET &&
                         nx->extraCamN + TWOCAM_MAX + gres <= NX_MAX_EXTRA_CAMS, 1))
        return true;
    if (nx->sharpPass != 0u) return false;
    nxFlushNow(nx, true, NX_WHY_CAP);
    return needCmd <= NX_MAX_CMDS && needAux <= NX_MAX_AUX && needText <= NX_MAX_TEXT;
}

// A slice calls one renderer entry per slot: a draw admitted under another drains the slice first.
#define NX_TERM_USE(nx, field, entry)                                                                \
    do {                                                                                             \
        if (__builtin_expect((nx)->term.field != (entry), 0)) {                                     \
            if ((nx)->term.field != nullptr && (nx)->cmdN != 0) nxFlushNow((nx), true, NX_WHY_TERM); \
            (nx)->term.field = (entry);                                                              \
        }                                                                                            \
    } while (0)

// Steps 3 and 4 for a sprite. `item` is what the cameras hand the chain (after Napstablook's swap), `camItem` what the
// cameras' own entry is called with. NX_ADMIT, or the NX_WHY_* to sync with (and *detail). A caller that records the
// draw's NX_OP_SPRITE flags passes `spriteFlags` (0 on entry): NX_SPRITE_ART for a battle button smalltext draws from its
// atlas (nhReplayArt), NX_SPRITE_KEEP_BOXEDGE for a draw boxedge leaves as it came (the replay skips its fit); nullptr:
// the cameras' own or a batch, which records neither (an art button or a boxedge draw syncs).
// NH_R8_REC_FAST answers a repeat from two caches. admitItem: the hook walk below found no refusal for the item in
// this slice; its tests read only the item, the SOUL setting (in the key) and tables made at the data's load (KR, card,
// art and SOUL maps, pixgrid's slots), and the scale limit keeps boxedge out. Terminal slots (CtrNeonX_termFastCtx):
// the terminal's answer, Magic's with it, for this entry, frame, surface, room, object and item; pen and dialogue are
// live. Magic's test reads those (the item is the sprite and sub-image), the setting, which changes only before a frame
// begins, and global.battlegroup: only five objects' Draw events can write that, none where a Magic row asks for a group
// (tools/layout/test_magic_group.py guards it). A shield arrow's answer waits for its tiles (CtrArrow_settled).
// An atlas button's OK answer fills a terminal slot (below), but admitItem never holds one, and with smalltext in the
// live chain only an admitItem hit reaches the terminal slots: a hit answers without the art flag (or the caller's or
// HUD key's test), so a button always walks its art admission again.
int32_t CtrMagic_tagReplayItem(struct Renderer* renderer, int32_t item); // (ctr_magic.h)
bool CtrArrow_settled(const struct Renderer* renderer, int32_t item);     // (ctr_magic.h)
#ifndef CTRPORT_M0B_T1
static NX_M0B_COLD void nxMagicAskAgain(Renderer* r, const void* entry, const Instance* owner, int32_t item, uint32_t kept) {
    const uint32_t live = CtrNeonX_terminal(r, NX_SLOT_S, entry, owner, item);
    nxMagicAsked.asked++;
    if (live != kept && nxMagicAsked.wrong++ < 20u)
        logInfo("neonx-magic: WRONG frame %d object %d item %d kept %u live %u\n", (int) r->runner->frameCount,
                (int) owner->objectIndex, (int) item, (unsigned) kept, (unsigned) live);
}
#endif
static NX_M0B_CODE uint32_t nxAdmitS(NxState* nx, Renderer* r, const Instance* owner, int32_t item, int32_t camItem,
                                     float ox, float oy, float xs, float ys, float ang, float* alphaIn, uint32_t* detail,
                                     uint8_t* spriteFlags, bool vine) {
    NxSpriteFn cam = nx->prevTc.drawSprite;
    if (__builtin_expect((CtrAsr_spikeOff & NH_R8_REC_FAST) == 0u &&
                         cam == NX_CAM_SPRITE && fabsf(xs) <= 2.5f && fabsf(ys) <= 2.5f &&
                         nx->sliceGen != 0u && nx->termFast != nullptr &&
                         owner != nullptr && owner->objectIndex >= 0 &&
                         r->runner != nullptr && r->runner->vmContext != nullptr &&
                         r->runner->vmContext->currentEventType == EVENT_DRAW, 1)) {
        uint32_t genSoul = (nx->sliceGen << 1) | (CtrSc_stSoulOn ? 1u : 0u);
        const NhAdmitItemSlot* as = &nx->admitItem[(uint32_t) item & 63u];
        NxSpriteFn inFn = nx->inner->drawSprite;
        NxSpriteFn cand = nullptr;
        if (__builtin_expect(genSoul != 0u && as->genSoul == genSoul && as->item == item &&
                             (inFn == CtrSmartcompact_drawSprite || inFn == CtrSc_stDraw) &&
                             CtrSc_stPrev->drawSprite == CtrSc_boxedgeDraw &&
                             CtrSc_boxedgeSaved == CtrSc_pixgridDraw, 1)) {
            cand = CtrSc_pixgridInner->drawSprite;
            if (__builtin_expect((const void*) cand == CtrNeonX_fbrWatch && CtrNeonX_fbrWatch != nullptr, 0))
                cand = *CtrNeonX_fbrSaved;
        } else if (inFn == nx->term.s && inFn != nullptr &&
                   inFn != CtrSc_boxedgeDraw && inFn != CtrSc_pixgridDraw &&
                   ((const void*) inFn != CtrNeonX_fbrWatch || CtrNeonX_fbrWatch == nullptr)) {
            cand = inFn;
        }
        if (__builtin_expect(cand == nx->term.s && cand != nullptr, 1)) {
            const NxTermFastCtx* tfc = nx->termFast;
            if (__builtin_expect(!*tfc->penArmedPtr && !*tfc->dlgArmedPtr && *tfc->inFramePtr, 1)) {
                int32_t fobj = owner->objectIndex;
                const NxTermFastSlot* ts = &tfc->slots[(((uint32_t) fobj * 31u) ^ (uint32_t) item) & 63u];
                uint32_t sr = ((uint32_t) (*tfc->boundSurfPtr) & 0xFFFFu) | ((uint32_t) r->runner->currentRoomIndex << 16);
                if (__builtin_expect(ts->entry == (const void*) cand && ts->frame == *tfc->framePtr &&
                                     ts->surfRoom == sr && ts->obj == fobj && ts->item == item, 1)) {
                    const uint32_t term = ts->term;
                    NX_ASR_COUNT(r8TermHit);
#ifndef CTRPORT_M0B_T1
                    if (__builtin_expect(nxMagicKeep == 2u, 0)) nxMagicAskAgain(r, (const void*) cand, owner, item, term);
#endif
                    if (__builtin_expect(term == NX_TERM_OK, 1) || (vine && term == NX_TERM_MAGIC_KEEP))
                        return *detail = term, NX_ADMIT;
                    // (a Magic answer, as the terminal's own below)
                    const bool sharp = nx->sharpPass == NX_KEEP_SHARP;
                    if (sharp && term == NX_TERM_MAGIC_KEEP) return *detail = NX_TERM_OK, NX_ADMIT;
                    return *detail = sharp ? NX_TERM_BONE_SNAP : term, NX_WHY_OWNER;
                }
            }
        }
    }
    if (__builtin_expect(cam != NX_CAM_SPRITE, 0)) {
#ifdef M0B_SWIPE
        if (cam != m0bSpriteClientCam) return *detail = 2, NX_WHY_CAMHOOK;
        int32_t claim = m0bSpriteClientClaim(r, owner, camItem, xs, ys, ang, *alphaIn, false);
        if (claim > 0) return *detail = 1, NX_WHY_CAMHOOK;
        if (claim < 0) *alphaIn = 1.0f; // same operand the camera client hands its downstream entry
#else
        return *detail = 2, NX_WHY_CAMHOOK;
#endif
    }
    const float alpha = *alphaIn;
    NxSpriteFn e = nx->inner->drawSprite;
    for (uint32_t k = 0; k < 5u; k++) {
        if (e == CtrSmartcompact_drawSprite || e == CtrSc_stDraw) {
            // smalltext acts on its KR frame, a soul frame, a card frame and a battle button frame, and on no other (the
            // fold's own test)
            uint32_t t1 = (uint32_t) item + 1u;
            if (t1 == (uint32_t) CtrSc_stKr || t1 == (uint32_t) CtrSc_stCardTpag[0] || t1 == (uint32_t) CtrSc_stCardTpag[1] ||
                (CtrSc_stSoulOn && CtrSc_stSoulMapCount > (uint32_t) item && CtrSc_stSoulMap[item] != 0))
                return *detail = 1, NX_WHY_HOOK;
            // A button it draws from its atlas is recorded as such; where it hands one on, the chain below draws it,
            // so the walk goes on either way (a view the atlas can't take at replay draws it as the cameras would).
            if (CtrSc_stArtHas(item)) {
                if (spriteFlags == nullptr || !CtrSc_stArtActs(CtrSc_stKeys, item, xs, ys, ang)) return *detail = 1, NX_WHY_HOOK;
                *spriteFlags |= NX_SPRITE_ART;
            }
            e = CtrSc_stPrev->drawSprite;
        } else if (e == CtrSc_boxedgeDraw) {
            // boxedge moves a stretched, unrotated, opaque, normally blended draw (its own test) by the panel's own fit,
            // except the battle border's item (its exemption) and a draw its fit is proven to leave as it came on every
            // panel (CtrNeonX_boxedgeLeaves, with the real origin). The blend is the frame's as recorded (the setters are
            // recorded, not applied: the renderer's own is stale here).
            if (ang == 0.0f && alpha >= 1.0f && (fabsf(xs) > 2.5f || fabsf(ys) > 2.5f) &&
                nx->curState.blendFactors.src == bm_src_alpha && nx->curState.blendFactors.dst == bm_inv_src_alpha &&
                !CtrM0b_boxedgeBorder(r, item)) {
                // Kept only for a caller that records the flag, never with an atlas button's (its replay is the atlas's),
                // never with a world change pending (it has not reached the projection the fitter reads), and never in a
                // native strike scene (nxDrawSprite's Top continuation rides on boxedge's sync). Also keep the stock
                // path for alpha above 1: it saturates before a piece fade, whereas the recorder multiplies first.
                if (spriteFlags == nullptr || *spriteFlags != 0u || nx->strikeScene || alpha > 1.0f ||
                    memcmp(&nx->curState.world, &nx->initState.world, sizeof(Matrix4f)) != 0 ||
                    !CtrNeonX_boxedgeLeaves(r, item, ox, oy, xs, ys))
                    return *detail = NX_HOOK_BOXEDGE, NX_WHY_HOOK;
                *spriteFlags |= NX_SPRITE_KEEP_BOXEDGE;
            }
            e = CtrSc_boxedgeSaved != nullptr ? CtrSc_boxedgeSaved : ((const RendererVtable*) Boxedge_refs[0])->drawSprite;
        } else if (e == CtrSc_pixgridDraw) {
            if (item == CtrSc_pixgridSlot[(item & 8) >> 2]) return *detail = 3, NX_WHY_HOOK; // (pixgrid keeps its slot's)
            e = CtrSc_pixgridInner->drawSprite;
        } else if ((const void*) e == CtrNeonX_fbrWatch && CtrNeonX_fbrWatch != nullptr) {
            e = *CtrNeonX_fbrSaved; // (the fine runs' watch: passes the draw on unchanged; a recorded draw proves no run)
        } else {
            break;
        }
    }
    if ((CtrAsr_spikeOff & NH_R8_REC_FAST) == 0u && nx->sliceGen != 0u && (spriteFlags == nullptr || *spriteFlags == 0u) &&
        (nx->inner->drawSprite == CtrSmartcompact_drawSprite || nx->inner->drawSprite == CtrSc_stDraw) &&
        CtrSc_stPrev->drawSprite == CtrSc_boxedgeDraw && CtrSc_boxedgeSaved == CtrSc_pixgridDraw) {
        NhAdmitItemSlot* as = &nx->admitItem[(uint32_t) item & 63u];
        as->genSoul = (nx->sliceGen << 1) | (CtrSc_stSoulOn ? 1u : 0u);
        as->item = item;
    }
    uint32_t term = CtrNeonX_terminal(r, NX_SLOT_S, (const void*) e, owner, item);
    if ((term == NX_TERM_OK || term == NX_TERM_MAGIC_KEEP || term == NX_TERM_MAGIC_SNAP) &&
        (CtrAsr_spikeOff & NH_R8_REC_FAST) == 0u && nx->termFast != nullptr &&
        owner != nullptr && owner->objectIndex >= 0 && r->runner != nullptr && r->runner->vmContext != nullptr &&
        r->runner->vmContext->currentEventType == EVENT_DRAW && *nx->termFast->inFramePtr && CtrArrow_settled(r, item)) {
        const NxTermFastCtx* tfc = nx->termFast;
        NxTermFastSlot* ts = &tfc->slots[(((uint32_t) owner->objectIndex * 31u) ^ (uint32_t) item) & 63u];
        ts->entry = (const void*) e;
        ts->frame = *tfc->framePtr;
        ts->surfRoom = ((uint32_t) (*tfc->boundSurfPtr) & 0xFFFFu) | ((uint32_t) r->runner->currentRoomIndex << 16);
        ts->obj = owner->objectIndex;
        ts->item = item;
        ts->term = term;
    }
    if (__builtin_expect(term != NX_TERM_OK, 0)) {
        // A kept boxedge draw is recorded as a plain sprite alone: any other answer syncs, as boxedge's own test did.
        if (spriteFlags != nullptr && (*spriteFlags & NX_SPRITE_KEEP_BOXEDGE) != 0u) return *detail = NX_HOOK_BOXEDGE, NX_WHY_HOOK;
        // The atlas intercepts before the terminal's owner effects. If a view declines the atlas, those effects
        // would need the live owner instead: keep this draw under the camera chain, not a snap or latch command.
        if (spriteFlags != nullptr && *spriteFlags != 0u) return *detail = 1, NX_WHY_HOOK;
        if (term != NX_TERM_HEART_SEEN && !(vine && term == NX_TERM_MAGIC_KEEP)) {
            // (a bone piece's sprite: OWNER with its entry in force; nxDrawSprite records it as NX_OP_SPRITE_SNAP)
            if (term >= NX_TERM_BONE_SNAP) NX_TERM_USE(nx, s, e);
            if ((term == NX_TERM_MAGIC_KEEP && nx->sharpPass == NX_KEEP_SHARP) ||
                (term == NX_TERM_MAGIC_ART && nx->sharpPass == NX_KEEP_ART))
                return *detail = NX_TERM_OK, NX_ADMIT;
            if (term == NX_TERM_MAGIC_SNAP && nx->sharpPass == NX_KEEP_SHARP) term = NX_TERM_BONE_SNAP;
            if (term != NX_TERM_UNKNOWN) return *detail = term, NX_WHY_OWNER;
            nx->unkEntry = (const void*) e;
            return *detail = NX_SLOT_S, NX_WHY_UNKNOWN;
        }
    }
    NX_TERM_USE(nx, s, e);
    *detail = term; // HEART_SEEN takes the SOUL latch; MAGIC_KEEP on a vine carries its verdict to replay.
    return NX_ADMIT;
}

// Steps 3 and 4 for a part, a coloured part or a four-point sprite: no hook goes in front of those entries, so the one
// under the cameras must be the renderer's own.
static NX_M0B_CODE uint32_t nxAdmitSlot(NxState* nx, Renderer* r, uint32_t slot, const Instance* owner, int32_t item,
                                        uint32_t* detail, bool vineCrisp) {
    uint32_t term;
    const void* entry;
    if (slot == NX_SLOT_P) {
        if (__builtin_expect(nx->prevTc.drawSpritePart != m0bTcDrawSpritePart, 0)) return *detail = 2, NX_WHY_CAMHOOK;
        entry = (const void*) nx->inner->drawSpritePart;
        if (entry == CtrNeonX_fbrParts[0][0] || entry == CtrNeonX_fbrParts[1][0]) // (a border part: its entry's draw)
            entry = CtrNeonX_fbrParts[entry == CtrNeonX_fbrParts[0][0] ? 0 : 1][1];
        term = CtrNeonX_terminal(r, slot, entry, owner, item);
        if (term == NX_TERM_OK || term >= NX_TERM_BONE_SNAP) NX_TERM_USE(nx, p, (__typeof__(nx->term.p)) entry);
        if (__builtin_expect(term > NX_TERM_BONE_SNAP, 0) && nx->sharpPass == NX_KEEP_SHARP)
            term = term == NX_TERM_MAGIC_KEEP ? NX_TERM_OK : NX_TERM_BONE_SNAP;
    } else if (slot == NX_SLOT_PC) {
        if (__builtin_expect(nx->prevTc.drawSpritePartColor != m0bTcDrawSpritePartColor, 0)) return *detail = 2, NX_WHY_CAMHOOK;
        entry = (const void*) nx->inner->drawSpritePartColor;
        term = CtrNeonX_terminal(r, slot, entry, owner, item);
        if (term == NX_TERM_OK) NX_TERM_USE(nx, pc, nx->inner->drawSpritePartColor);
    } else {
        if (__builtin_expect(nx->prevTc.drawSpritePos != m0bTcDrawSpritePos, 0)) return *detail = 2, NX_WHY_CAMHOOK;
        entry = (const void*) nx->inner->drawSpritePos;
        term = CtrNeonX_terminal(r, slot, entry, owner, item);
        if (term == NX_TERM_OK) NX_TERM_USE(nx, pos, nx->inner->drawSpritePos);
    }
    if (__builtin_expect(term == NX_TERM_OK, 1) || (vineCrisp && slot == NX_SLOT_P && term == NX_TERM_MAGIC_KEEP)) return NX_ADMIT;
    if (term != NX_TERM_UNKNOWN) return *detail = term, NX_WHY_OWNER;
    nx->unkEntry = entry;
    return *detail = slot, NX_WHY_UNKNOWN;
}

NX_M0B_INL const Instance* nxOwner(const Renderer* r) {
    const VMContext* vm = r->runner != nullptr ? r->runner->vmContext : nullptr;
    return vm != nullptr ? vm->currentInstance : nullptr;
}

NX_M0B_INL uint32_t nxFnvBytes(uint32_t h, const void* ptr, size_t len) {
    const uint8_t* b = (const uint8_t*) ptr;
    for (size_t i = 0; i < len; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

// Fast per-camera / per-panel command bucket append (NH_BUCKETS) — out-of-line body cuts ~12 KB from .text.hot.neonx!
static NX_M0B_CODE void nhBucketPushImpl(NxState* nx, uint32_t idx, uint8_t op, uint8_t mask, uint8_t customIdx) {
    uint16_t u = (uint16_t) idx;
    if (__builtin_expect(op >= NX_OP_STATE_FIRST, 0)) {
        for (uint32_t b = 0; b < NX_BUCKETS_N; b++) nx->buckets[b][nx->bucketN[b]++] = u;
        return;
    }
    if (__builtin_expect(op == NX_OP_FILL_PANEL, 0)) {
        if ((mask & 1u) != 0) nx->buckets[TWOCAM_MAX][nx->bucketN[TWOCAM_MAX]++] = u;
        if ((mask & 2u) != 0) nx->buckets[TWOCAM_MAX + 1][nx->bucketN[TWOCAM_MAX + 1]++] = u;
        return;
    }
    if (__builtin_expect(mask == 0x40u, 0)) {
        nx->buckets[NX_BUCKET_GROUP][nx->bucketN[NX_BUCKET_GROUP]++] = u;
        return;
    }
    if (__builtin_expect((mask & 0x80u) != 0, 0)) {
        nx->hasCustom = 1;
        uint8_t pm = nx->customSets[customIdx].panelMask;
        if ((pm & 1u) != 0) nx->buckets[TWOCAM_MAX + 0][nx->bucketN[TWOCAM_MAX + 0]++] = u;
        if ((pm & 2u) != 0) nx->buckets[TWOCAM_MAX + 1][nx->bucketN[TWOCAM_MAX + 1]++] = u;
        return;
    }
    if ((mask & nx->topMask) != 0) nx->buckets[TWOCAM_MAX + 0][nx->bucketN[TWOCAM_MAX + 0]++] = u;
    if ((mask & nx->botMask) != 0) nx->buckets[TWOCAM_MAX + 1][nx->bucketN[TWOCAM_MAX + 1]++] = u;
    if (!nx->hasCustom && !nx->fillPanels) {
        for (uint32_t m = mask; m != 0; m &= m - 1u) {
            uint32_t ci = (uint32_t) __builtin_ctz(m);
            if (ci < TWOCAM_MAX) nx->buckets[ci][nx->bucketN[ci]++] = u;
        }
    }
}

NX_M0B_INL void nxBucketPush(NxState* nx, uint32_t idx, uint8_t op, uint8_t mask, uint8_t customIdx) {
    if (__builtin_expect(nx->useBuckets != 0u, 1)) nhBucketPushImpl(nx, idx, op, mask, customIdx);
}

static NX_M0B_COLD void nxBuildSigs(const M0b* m, const M0bTc* t, NxTopoSig* ts, NxGeomSig* gs) {
    memset(ts, 0, sizeof(*ts));
    memset(gs, 0, sizeof(*gs));
    ts->room = (int16_t) m->battle.room;
    ts->group = (int16_t) m->battle.group;
    ts->battleGen = m->battle.gen;
    ts->interval = (const void*) m->frame.interval;
    ts->phase = m->frame.phase;
    ts->held = m->frame.held;
    ts->panels = m->frame.panels;
    ts->groupCount = m->frame.groupCount;
    ts->placementCount = m->frame.placementCount;
    ts->camCount = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    uint8_t onm = 0, pm = 0;
    for (uint32_t i = 0; i < ts->camCount; i++) {
        if (t->pair.cam[i].on) onm |= (uint8_t) (1u << i);
        if (t->pair.cam[i].panel == TWOCAM_PANEL_BOTTOM) pm |= (uint8_t) (1u << i);
    }
    _Static_assert(TWOCAM_MAX <= 7, "topology signature reserves the high bit for the draw hook");
    ts->camOnAndHook = (uint8_t) (onm | (t->pair.drawHookOn ? 0x80u : 0u));
    ts->camPanelMask = pm;
    uint32_t sm = 0;
    uint32_t pc = m->frame.placementCount < COMPOSE_MAX_PLACEMENTS ? m->frame.placementCount : COMPOSE_MAX_PLACEMENTS;
    for (uint32_t i = 0; i < pc; i++) {
        if (m->frame.placements[i].stay) sm |= (1u << i);
    }
    ts->stayMask = sm;
    ts->tailGen = m->frame.tails != nullptr ? m->frame.tails->gen : 0u;
    memcpy(ts->on, m->frame.on, sizeof(ts->on));

    gs->phaseT = m->frame.phaseT;
    gs->alpha[0] = m->frame.alpha[0];
    gs->alpha[1] = m->frame.alpha[1];
    gs->splitLift = m->frame.splitLift;
    gs->splitRide = m->frame.splitRide;
    gs->splitTop = m->frame.splitTop;
    gs->splitPlace = m->frame.splitPlace;
    gs->nodes = m->frame.nodes;
    gs->probeHave = m->frame.probeHave;
    gs->mapKey = m->frame.mapKey;
    bool useV3 = (CtrNeonX_mask & NH_RULE_V3) != 0;
    uint32_t lh = 2166136261u;
    if (!useV3) {
        const uint32_t* lp = (const uint32_t*) (const void*) m->frame.line;
        uint32_t lw = (uint32_t) (sizeof(m->frame.line) / 4u);
        for (uint32_t i = 0; i < lw; i++) lh = (lh ^ lp[i]) * 16777619u;
    }
    gs->lineHash = lh;
    uint32_t fh = 2166136261u;
    if (useV3) {
        uint32_t cc = m->frame.clipCount < COMPOSE_MAX_CLIPS ? m->frame.clipCount : COMPOSE_MAX_CLIPS;
        uint32_t pcnt = m->frame.pieceCount < COMPOSE_MAX_FRAME_PIECES ? m->frame.pieceCount : COMPOSE_MAX_FRAME_PIECES;
        uint32_t gcnt = m->frame.groupCount < COMPOSE_MAX_GROUP ? m->frame.groupCount : COMPOSE_MAX_GROUP;
        fh = nxFnvBytes(fh, m->frame.clips, cc * sizeof(ComposeRect));
        fh = nxFnvBytes(fh, m->frame.pieces, pcnt * sizeof(ComposePiece));
        if (gcnt > 0u) {
            fh = nxFnvBytes(fh, m->frame.group, gcnt * sizeof(ComposePiece));
            fh = nxFnvBytes(fh, m->frame.groupChannel, gcnt);
        }
    } else {
        fh = nxFnvBytes(fh, m->frame.clips, sizeof(m->frame.clips));
        fh = nxFnvBytes(fh, m->frame.pieceMap, sizeof(m->frame.pieceMap));
        fh = nxFnvBytes(fh, m->frame.pieceChannel, sizeof(m->frame.pieceChannel));
        // A probe channel's alpha is the piece's own (compose_pack.h COMPOSE_CHANNEL_PROBE), in no frame alpha above:
        // a new step of it is a new placement map, as a copy's fade is through gs->alpha.
        uint32_t pcnt = m->frame.pieceCount < COMPOSE_MAX_FRAME_PIECES ? m->frame.pieceCount : COMPOSE_MAX_FRAME_PIECES;
        for (uint32_t i = 0; i < pcnt; i++)
            if (m->frame.pieceChannel[i] == COMPOSE_CHANNEL_PROBE) fh = nxFnvBytes(fh, &m->frame.pieces[i].alpha, 1u);
    }
    fh = nxFnvBytes(fh, m->frame.two, sizeof(m->frame.two));
    // The cameras themselves (offset, clip, panel, seat) are not hashed here: nxSyncRuleTable compares them exactly
    // and a change is a new placement map (a mask names camera bits; twocamspec's seat follows the last frame's seen
    // placements), so the stock adapter's caches (nxShouldBumpCacheGen) move with them whatever this hash says. In
    // every room, Omega's included: a hash collision cannot keep a reseated camera's stale mask. Raw
    // m->frame.probe[] stays out: its ticking values (timers, ratings) would flush the caches every frame while the
    // cameras, clips and lines they feed stay identical.
    gs->frameHash = fh;
    gs->cy = m->frame.cy;
}

// Eagerly translate all frame placements (<= 32) directly from ComposeFrame.pieces[] on placeGen change.
// Populates plain (1), custom (2), culled (3), fadeMixed (4), group-target (6), and hazard latch (7).
static NX_M0B_COLD void nhBuildPlaceMap(NxState* nx, const M0bTc* t, const M0b* m) {
    const ComposeFrame* f = &m->frame;
    uint32_t flags = CtrNeonX_mask;
    bool deferGrp = (flags & NH_DEFER_GROUP) != 0;
    uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    uint32_t pcnt = f->placementCount < COMPOSE_MAX_PLACEMENTS ? f->placementCount : COMPOSE_MAX_PLACEMENTS;
    uint32_t pgen = nx->placeGen;

    for (uint32_t pi = 0; pi < pcnt; pi++) {
        NxPlaceMap* pm = &nx->placeMap[pi];
        pm->placeGen = pgen;
        pm->sliceGen = 0;
        pm->kind = 0u;
        pm->sliceTag = 0u;
        pm->fadeN = 0u;
        pm->grpMask = 0u;

        const ComposePlacement* pl = &f->placements[pi];
        if ((uint32_t) pl->first + (uint32_t) pl->count > COMPOSE_MAX_FRAME_PIECES) continue;

        bool ok = true;
        bool hasLatch = false;
        bool hasGroup = false;
        uint8_t grpMask = 0u;
        int16_t grpClip[4] = { 0, 0, 0, 0 };
        TwoCamCamera pcams[TWOCAM_MAX];
        uint8_t palphas[TWOCAM_MAX];
        uint32_t pn = 0u;

        for (uint32_t k = 0; k < pl->count && ok; k++) {
            const ComposePiece* p = &f->pieces[pl->first + k];
            if ((p->flags & (COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_SEAM_MIRROR)) != 0 || p->op != COMPOSE_OP_TRANSLATE) {
                ok = false; break;
            }
            if ((p->flags & (COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS)) != 0) {
                hasLatch = true;
                continue;
            }
            if (p->panel == COMPOSE_PANEL_GROUP) {
                if (hasLatch) { ok = false; break; }
                uint8_t gm = p->alpha;
                if (gm == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
                if (deferGrp) {
                    if (!hasGroup) {
                        hasGroup = true;
                        grpMask = gm;
                        grpClip[0] = p->clipRect.x0; grpClip[1] = p->clipRect.y0;
                        grpClip[2] = p->clipRect.x1; grpClip[3] = p->clipRect.y1;
                    } else if (grpMask == gm && grpClip[0] == p->clipRect.x0 && grpClip[2] == p->clipRect.x1 &&
                               p->clipRect.y0 <= grpClip[3] && p->clipRect.y1 >= grpClip[1]) {
                        if (p->clipRect.y0 < grpClip[1]) grpClip[1] = p->clipRect.y0;
                        if (p->clipRect.y1 > grpClip[3]) grpClip[3] = p->clipRect.y1;
                    } else {
                        ok = false; break;
                    }
                } else {
                    ok = false; break;
                }
                continue;
            }
            if (p->panel >= COMPOSE_PANELS) { ok = false; break; }
            int32_t dx = (int32_t) p->dx, dy = (int32_t) p->dy;
            if ((float) dx != p->dx || (float) dy != p->dy || dx < -32768 || dx > 32767 || dy < -32768 || dy > 32767) {
                ok = false; break;
            }
            int16_t cl[4] = { p->clipRect.x0, p->clipRect.y0, p->clipRect.x1, p->clipRect.y1 };
            if (cl[0] >= cl[2] || cl[1] >= cl[3] || p->alpha == 0u) continue;
            uint8_t pan = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
            // Coalesce touching vertical bands with identical panel, offset, x-span, and alpha (matches twocamspec.c:103).
            bool merged = false;
            for (uint32_t i = 0; i < pn; i++) {
                if (pcams[i].panel == pan && pcams[i].dx == (int16_t) dx && pcams[i].dy == (int16_t) dy &&
                    palphas[i] == p->alpha && pcams[i].clip[0] == cl[0] && pcams[i].clip[2] == cl[2] &&
                    cl[1] <= pcams[i].clip[3] && cl[3] >= pcams[i].clip[1]) {
                    if (cl[1] < pcams[i].clip[1]) pcams[i].clip[1] = cl[1];
                    if (cl[3] > pcams[i].clip[3]) pcams[i].clip[3] = cl[3];
                    merged = true;
                    break;
                }
            }
            if (!merged) {
                if (pn >= TWOCAM_MAX) { ok = false; break; }
                pcams[pn].on = 1u;
                pcams[pn].panel = pan;
                pcams[pn].dx = (int16_t) dx; pcams[pn].dy = (int16_t) dy;
                memcpy(pcams[pn].clip, cl, sizeof(cl));
                palphas[pn] = p->alpha;
                pn++;
            }
        }
        if (!ok) continue;
        if (hasLatch) {
            if (!hasGroup && TwoCam_latchHook != nullptr) {
                TwoCamLatchInfo info;
                if (TwoCam_latchHook(&t->pair, (uint8_t) pi, &info) && info.ok != 0 && info.unlandedMask != 0) {
                    pm->kind = 7u;
                    pm->mask = info.landedMask;
                    pm->custN = info.unlandedMask;
                    pm->minLandRow = info.minLandRow;
                }
            }
            continue;
        }
        if (hasGroup) {
            uint32_t gcnt = f->groupCount < COMPOSE_MAX_GROUP ? f->groupCount : COMPOSE_MAX_GROUP;
            bool anyShow = false;
            for (uint32_t gi = 0; gi < gcnt && ok; gi++) {
                if ((f->groupChannel[gi] & grpMask) == 0u) continue;
                const ComposePiece* gp = &f->group[gi];
                if (gp->alpha == 0u || gp->clipRect.x0 >= gp->clipRect.x1 || gp->clipRect.y0 >= gp->clipRect.y1) continue;
                if (gp->panel >= COMPOSE_PANELS || gp->op != COMPOSE_OP_TRANSLATE) { ok = false; break; }
                int32_t gdx = (int32_t) gp->dx, gdy = (int32_t) gp->dy;
                if ((float) gdx != gp->dx || (float) gdy != gp->dy || gdx < -32768 || gdx > 32767 || gdy < -32768 || gdy > 32767) {
                    ok = false; break;
                }
                if (gp->panel == COMPOSE_PANEL_TOP && (gp->clipRect.x0 < 40 || gp->clipRect.x1 > 360)) {
                    ok = false; break;
                }
                // Any co-resident non-group copy must be disjoint from every fading group copy so draw order is exact.
                uint8_t gpan = gp->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
                for (uint32_t i = 0; i < pn; i++) {
                    if (pcams[i].panel == gpan &&
                        pcams[i].clip[0] < gp->clipRect.x1 && gp->clipRect.x0 < pcams[i].clip[2] &&
                        pcams[i].clip[1] < gp->clipRect.y1 && gp->clipRect.y0 < pcams[i].clip[3]) {
                        ok = false; break;
                    }
                }
                anyShow = true;
            }
            if (!ok) continue;
            if (anyShow) {
                pm->kind = 6u;
                pm->grpMask = grpMask;
                memcpy(pm->grpClip, grpClip, sizeof(grpClip));
                pm->alphaMul = 1.0f;
                pm->fadeN = (uint8_t) pn;
                for (uint32_t i = 0; i < pn; i++) {
                    int32_t match = -1;
                    for (uint32_t ci = 0; ci < cams; ci++) {
                        const TwoCamCamera* bc = &t->pair.cam[ci];
                        if (bc->on && bc->panel == pcams[i].panel && bc->dx == pcams[i].dx && bc->dy == pcams[i].dy &&
                            memcmp(bc->clip, pcams[i].clip, sizeof(bc->clip)) == 0) {
                            match = (int32_t) ci; break;
                        }
                    }
                    if (match >= 0) { pm->fadeIsCust[i] = 0u; pm->fadeBit[i] = (uint8_t) (1u << match); }
                    else { pm->fadeIsCust[i] = 1u; pm->fadeBit[i] = 0u; pm->cust[i] = pcams[i]; }
                    pm->fadeMul[i] = palphas[i] == 255u ? 1.0f : (float) palphas[i] * (1.0f / 255.0f);
                }
                continue;
            }
            // No group copy visible -> fall through to emit only non-group copies (or culled if pn == 0)!
        }
        if (pn == 0u) {
            pm->kind = 3u;
            continue;
        }
        bool fadeMix = false;
        uint8_t a0 = palphas[0];
        for (uint32_t i = 1; i < pn; i++) {
            if (palphas[i] != a0) { fadeMix = true; break; }
        }
        if (fadeMix) {
            pm->kind = 4u;
            pm->fadeN = (uint8_t) pn;
            for (uint32_t i = 0; i < pn; i++) {
                int32_t match = -1;
                for (uint32_t ci = 0; ci < cams; ci++) {
                    const TwoCamCamera* bc = &t->pair.cam[ci];
                    if (bc->on && bc->panel == pcams[i].panel && bc->dx == pcams[i].dx && bc->dy == pcams[i].dy &&
                        memcmp(bc->clip, pcams[i].clip, sizeof(bc->clip)) == 0) {
                        match = (int32_t) ci; break;
                    }
                }
                if (match >= 0) { pm->fadeIsCust[i] = 0u; pm->fadeBit[i] = (uint8_t) (1u << match); }
                else { pm->fadeIsCust[i] = 1u; pm->fadeBit[i] = 0u; pm->cust[i] = pcams[i]; }
                pm->fadeMul[i] = palphas[i] == 255u ? 1.0f : (float) palphas[i] * (1.0f / 255.0f);
            }
            continue;
        }
        pm->alphaMul = a0 == 255u ? 1.0f : (float) a0 * (1.0f / 255.0f);
        uint8_t bmask = 0u;
        bool allBase = true;
        for (uint32_t i = 0; i < pn; i++) {
            int32_t match = -1;
            for (uint32_t ci = 0; ci < cams; ci++) {
                const TwoCamCamera* bc = &t->pair.cam[ci];
                if (bc->on && bc->panel == pcams[i].panel && bc->dx == pcams[i].dx && bc->dy == pcams[i].dy &&
                    memcmp(bc->clip, pcams[i].clip, sizeof(bc->clip)) == 0) {
                    match = (int32_t) ci; break;
                }
            }
            if (match >= 0 && ((bmask >> match) & 1u) == 0u) bmask |= (uint8_t) (1u << match);
            else { allBase = false; break; }
        }
        if (allBase && bmask != 0u) {
            pm->kind = 1u;
            pm->mask = bmask;
        } else {
            pm->kind = 2u;
            pm->custN = (uint8_t) pn;
            memcpy(pm->cust, pcams, pn * sizeof(TwoCamCamera));
        }
    }
}

static NX_M0B_COLD bool nxSyncRuleTable(NxState* nx, const M0b* m, const M0bTc* t) {
    uint32_t cn = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    const bool camDiff = !nx->camValid || memcmp(nx->prevCam, t->pair.cam, cn * sizeof(TwoCamCamera)) != 0;
    if (camDiff) {
        memset(nx->prevCam, 0, sizeof(nx->prevCam));
        memcpy(nx->prevCam, t->pair.cam, cn * sizeof(TwoCamCamera));
        nx->camValid = 1;
        if (++nx->custGen == 0) nx->custGen = 1;
        nx->ruleCustN = 0;
    }
    NxTopoSig ts;
    NxGeomSig gs;
    nxBuildSigs(m, t, &ts, &gs);
    bool topoDiff = !nx->sigValid || memcmp(&nx->topoSig, &ts, sizeof(ts)) != 0;
    bool geomDiff = camDiff || !nx->sigValid || memcmp(&nx->geomSig, &gs, sizeof(gs)) != 0;
    if (topoDiff || gs.cy != nx->geomSig.cy) {
        nx->fontGen++;
        if (nx->fontGen == 0) nx->fontGen = 1;
    }
    if (!nx->sigValid || gs.lineHash != nx->lastLineHash) {
        nx->lastLineHash = gs.lineHash;
        nx->lineGen++;
        if (nx->lineGen == 0) nx->lineGen = 1;
    }
    if (topoDiff) {
        nx->topoSig = ts;
        nx->topoGen++;
        if (nx->topoGen == 0) {
            memset(nx->objGen, 0, sizeof(nx->objGen));
            for (uint32_t i = 0; i < NX_MAX_SITE_SLOTS; i++) nx->siteRule[i].gen = 0;
            nx->topoGen = 1;
        }
        nx->ruleCustN = 0;
        nx->stats.topoRebuilds++;
    }
    if (topoDiff || geomDiff) {
        nx->geomSig = gs;
        nx->sigValid = 1;
        nx->placeGen++;
        if (nx->placeGen == 0) {
            for (uint32_t i = 0; i < COMPOSE_MAX_PLACEMENTS; i++) nx->placeMap[i].placeGen = 0;
            nx->placeGen = 1;
        }
        if ((CtrNeonX_mask & (NH_RULE_V3 | NH_DEFER_GROUP)) != 0 &&
            m->frame.route == COMPOSE_ROUTE_COMPOSED) {
            nhBuildPlaceMap(nx, t, m);
        }
        nx->ruleGen++;
        if (nx->ruleGen == 0) {
            memset(nx->objGen, 0, sizeof(nx->objGen));
            for (uint32_t i = 0; i < NX_MAX_SITE_SLOTS; i++) nx->siteRule[i].gen = 0;
            nx->ruleGen = 1;
        }
        nx->stats.ruleRebuilds++;
        return true;
    }
    return false;
}

NX_M0B_INL uint32_t nxActiveRuleGen(const NxState* nx) {
    return (CtrNeonX_mask & (NH_RULE_V2 | NH_RULE_V3)) != 0 ? nx->topoGen : nx->ruleGen;
}

static NX_M0B_CODE uint8_t nxAddCustomSet(NxState* nx, const TwoCamCamera* cams, uint32_t n) {
    if (n == 0 || n > TWOCAM_MAX) return 0;
    for (uint32_t i = nx->customSetN; i > 0; i--) {
        uint32_t li = i - 1u;
        const NxCustomSet* prev = &nx->customSets[li];
        if (prev->count == n && memcmp(&nx->extraCams[prev->first], cams, n * sizeof(TwoCamCamera)) == 0) {
            return (uint8_t) (0x80u | li);
        }
    }
    if (nx->customSetN >= NX_MAX_CUSTOM_SET || nx->extraCamN + n > NX_MAX_EXTRA_CAMS) return 0;
    uint32_t idx = nx->customSetN++;
    NxCustomSet* cs = &nx->customSets[idx];
    cs->first = (uint8_t) nx->extraCamN;
    cs->count = (uint8_t) n;
    uint8_t pm = 0, sTop = 0xFFu, sBot = 0xFFu;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t ei = (uint8_t) (cs->first + i);
        nx->extraCams[nx->extraCamN++] = cams[i];
        if (cams[i].on) {
            if (cams[i].panel == TWOCAM_PANEL_BOTTOM) {
                pm |= 2u;
                sBot = (sBot == 0xFFu) ? ei : 0xFEu;
            } else {
                pm |= 1u;
                sTop = (sTop == 0xFFu) ? ei : 0xFEu;
            }
        }
    }
    cs->panelMask = pm;
    cs->singleTop = sTop;
    cs->singleBot = sBot;
    cs->pad[0] = cs->pad[1] = cs->pad[2] = 0;
    return (uint8_t) (0x80u | idx);
}

static NX_M0B_COLD uint8_t nxAllocRuleCust(NxState* nx, const TwoCamCamera* cams, uint32_t n) {
    if (n == 0 || n > TWOCAM_MAX) return 0xFFu;
    for (uint32_t i = 0; i < nx->ruleCustN; i++) {
        if (nx->ruleCust[i].count == n && memcmp(nx->ruleCust[i].cam, cams, n * sizeof(TwoCamCamera)) == 0) {
            return (uint8_t) i;
        }
    }
    if (nx->ruleCustN >= NX_MAX_RULE_CUST) return 0xFFu;
    uint32_t idx = nx->ruleCustN++;
    nx->ruleCust[idx].count = (uint8_t) n;
    memcpy(nx->ruleCust[idx].cam, cams, n * sizeof(TwoCamCamera));
    return (uint8_t) idx;
}

// Cold tail of nhLookupPlace (keeps nxDrawSprite's hot path tiny inside the 16 KB L1I!).
static NX_M0B_COLD uint8_t nhLookupPlaceSlow(NxState* nx, M0bTc* t, NxPlaceMap* pm, uint8_t place,
                                             float* outAlphaMul, NxFadeSplit* outFade) {
    if (pm->kind == 2u) {
        uint8_t ctag = nxAddCustomSet(nx, pm->cust, pm->custN);
        if (ctag == 0u) return 0xFDu;
        pm->sliceTag = ctag;
        pm->sliceGen = nx->sliceGen;
        *outAlphaMul = pm->alphaMul;
        nxMarkSeen(t, place, 1u);
        if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; nx->stats.customCmds++; }
        return ctag;
    }
    if (pm->kind == 3u) {
        nxMarkSeen(t, place, 1u);
        if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; }
        return 0xFFu;
    }
    if (pm->kind == 4u && outFade != nullptr && (CtrNeonX_mask & NH_DEFER_FADE) != 0) {
        uint8_t fn = pm->fadeN;
        for (uint32_t k = 0; k < fn; k++) {
            uint8_t tg = pm->fadeIsCust[k] ? nxAddCustomSet(nx, &pm->cust[k], 1u) : pm->fadeBit[k];
            if (tg == 0u) return 0xFDu;
            outFade->tag[k] = tg;
            outFade->mul[k] = pm->fadeMul[k];
        }
        outFade->count = fn;
        outFade->pm = pm;
        nxMarkSeen(t, place, 1u);
        if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; nx->stats.fadeSplit++; }
        return 0xFCu; // fade split encoded in outFade
    }
    // (a group run is asked here, not credited: nhBeginOrExtendGroup prepares the run after any drain it makes, adds
    // the copies' camera sets and credits the draw only then; a run it refuses is the cameras' own draw)
    if (pm->kind == 6u && outFade != nullptr && nx->useBuckets != 0 &&
        (CtrNeonX_mask & NH_DEFER_GROUP) != 0 &&
        nx->curState.plainWorld && nx->curState.blendEnable &&
        nx->curState.blendMode == bm_normal && !nx->curState.alphaTestEnable &&
        !nx->curState.fogEnable && nx->curState.colorWriteMask == 0x0Fu) {
        outFade->count = pm->fadeN;
        outFade->pm = pm;
        outFade->place = place;
        outFade->land = nullptr;
        outFade->grpMask = pm->grpMask;
        memcpy(outFade->grpClip, pm->grpClip, sizeof(outFade->grpClip));
        *outAlphaMul = 1.0f;
        return 0xFBu; // offscreen group-target run (+ optional disjoint non-group copies in outFade)
    }
    return 0xFDu;
}

// O(1) lookup of placeMap[place] (NH_RULE_V2/V3). Returns 0xFD if placeMap slot needs population/fallback.
NX_M0B_INL uint8_t nhLookupPlace(NxState* nx, M0bTc* t, uint8_t place,
                                 float* outAlphaMul, NxFadeSplit* outFade) {
    if (__builtin_expect(place >= COMPOSE_MAX_PLACEMENTS, 0)) return 0xFDu;
    NxPlaceMap* pm = &nx->placeMap[place];
    if (__builtin_expect(pm->placeGen != nx->placeGen || pm->kind == 0u, 0)) return 0xFDu;
    if (__builtin_expect(pm->kind == 1u, 1)) {
        *outAlphaMul = pm->alphaMul;
        nxMarkSeen(t, place, 1u);
        if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; }
        return pm->mask;
    }
    if (__builtin_expect(pm->kind == 2u && pm->sliceGen == nx->sliceGen && pm->sliceTag != 0u, 1)) {
        *outAlphaMul = pm->alphaMul;
        nxMarkSeen(t, place, 1u);
        if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; nx->stats.customCmds++; }
        return pm->sliceTag;
    }
    return nhLookupPlaceSlow(nx, t, pm, place, outAlphaMul, outFade);
}

static NX_M0B_COLD void nxFlushNow(NxState* nx, bool isSync, uint32_t syncWhy);

// Close an open offscreen group-fade run by emitting NX_OP_GROUP_SHOW copies into panel buckets in exact draw order.
static NX_M0B_COLD void nhCloseGroupRun(NxState* nx, const M0b* m) {
    if (nx == nullptr || !nx->grpOpen || m == nullptr) return;
    nx->grpOpen = 0;
    nx->grpClosed = 1;
    if (nx->grpBox[0] >= nx->grpBox[2] || nx->grpBox[1] >= nx->grpBox[3]) return;
    ComposeRect box = { nx->grpBox[0], nx->grpBox[1], nx->grpBox[2], nx->grpBox[3] };
    ComposeRect src = { 0, 0, 0, 0 };
    ComposePiece pieces[COMPOSE_MAX_GROUP];
    uint32_t n = Compose_groupPieces(&m->frame, nx->grpMask, &box, pieces, &src);
    if (n > COMPOSE_MAX_GROUP) n = COMPOSE_MAX_GROUP;
    if (src.x0 >= src.x1 || src.y0 >= src.y1) return;
    for (uint32_t k = 0; k < n; k++) {
        const ComposePiece* p = &pieces[k];
        if (p->alpha == 0u || p->panel >= COMPOSE_PANELS || p->op != COMPOSE_OP_TRANSLATE) continue;
        if (p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
        if (nx->cmdN >= NX_MAX_CMDS) break;
        TwoCamCamera cam;
        cam.on = 1u;
        cam.panel = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
        cam.dx = (int16_t) p->dx;
        cam.dy = (int16_t) p->dy;
        cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
        cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
        uint8_t tg = nxAddCustomSet(nx, &cam, 1u);
        if (tg == 0u) break;
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        c->op = NX_OP_GROUP_SHOW;
        c->mask = 0x80u;
        c->customIdx = (uint8_t) (tg & 0x7Fu);
        c->flags = 0u;
        c->tpag = 0;
        c->color = (uint32_t) p->alpha;
        c->a = (float) src.x0; c->b = (float) src.y0;
        c->c = (float) src.x1; c->d = (float) src.y1;
        c->e = 0.0f; c->u0 = 0u; c->u1 = 0u;
        c->h = 1.0f;
        nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    }
}

NX_M0B_INL void nhEnsureNotGroup(NxState* nx, const M0b* m) {
    if (__builtin_expect(nx->grpOpen != 0u, 0)) nhCloseGroupRun(nx, m);
}

// ===[ Magic: Crisp on the recorded route ]===
// A Magic draw differs from an ordinary one in its item's Smart verdict alone (ctr_magic_legacy.inc's scoped call), so
// the verdict is recorded as blend and filter are: SET, the ordinary commands, CLOSE. The slice always ends in a CLOSE
// once a draw is recorded, and a drain in the middle of one closes the run first (nxFlushBody), so every pass over a
// slice, and a slice never replayed, leaves each item its own verdict. The next Magic draw takes back a CLOSE nothing
// was recorded after, so a volley is one run however many bullets and items it has. Smooth records none of this.
static NX_M0B_COLD void nhSharpClose(NxState* nx) {
    nhEnsureNotGroup(nx, m0bState);
    uint32_t last = nx->sharpLast - 1u, ci = nx->cmdN;
    nx->sharpLast = 0u;
    nx->cmdN = ci + 1u;
    nx->cmds[ci] = (NxCmd) { .op = NX_OP_SHARP_CLOSE, .u0 = ci - last };
    nxBucketPush(nx, ci, NX_OP_SHARP_CLOSE, 0u, 0u);
    nx->sharpTail = nx->cmdN;
    nx->sharpGen = nx->sliceGen;
    NX_SHARP_COUNT(closes);
}

// Room is made first (a full slice drains here, order-safe, and the draw starts the next one), so the draw's own asks
// for room cannot drain between its SET and its command. False: the cameras' own draw, nothing recorded.
static NX_M0B_COLD bool nhSharpBegin(NxState* nx, Renderer* r, int32_t item) {
    if (nxMagicKeep == 0u) return false;
    if (nx->grpOpen != 0u || !CtrNeonX_hasVerdicts(r) || !nxRoomFor(nx, NX_ROOM_CMDS(true, nx, 1u) + 2u, 16u, 0u) ||
        nx->onApp == 0u) {
        NX_SHARP_COUNT(declined);
        return false;
    }
    NX_SHARP_COUNT(draws);
    nx->sharpPass = NX_KEEP_SHARP;
    uint32_t last = 0u;
    if (nx->cmdN != 0u && nx->sharpTail == nx->cmdN && nx->sharpGen == nx->sliceGen &&
        nx->cmds[nx->cmdN - 1u].op == NX_OP_SHARP_CLOSE) {
        uint32_t ci = --nx->cmdN;
        if (nx->useBuckets) {
            for (uint32_t b = 0; b < NX_BUCKETS_N; b++) nx->bucketN[b]--; // (a state command is in every bucket)
        }
        last = ci - nx->cmds[ci].u0 + 1u;
        NX_SHARP_COUNT(joined);
        for (uint32_t at = last - 1u;; at -= nx->cmds[at].u0) {
            if (nx->cmds[at].tpag == item) { nx->sharpLast = last; return true; }
            if (nx->cmds[at].u0 == 0u) break;
        }
    }
    // An item sharp by its own verdict, exactly ITEM_KNOWN (nearly every bone), needs no SET, nor a run of such items a
    // CLOSE. It is still so at the replay: itemVerdict and Cmdlabel_smartMix write only over 0, the rest between slices.
    if (CtrNeonX_isSharp(r, item)) {
        nx->sharpLast = last;
        return true;
    }
    uint32_t ci = nx->cmdN++;
    nx->cmds[ci] = (NxCmd) { .op = NX_OP_SHARP_SET, .tpag = item, .u0 = last != 0u ? ci + 1u - last : 0u };
    nxBucketPush(nx, ci, NX_OP_SHARP_SET, 0u, 0u);
    NX_SHARP_COUNT(sets);
    nx->sharpLast = ci + 1u;
    return true;
}

// A shield arrow (NX_TERM_MAGIC_ART) needs no verdict: its record is the ordinary one, asked and placed by its own item
// as the cameras ask, then named the atlas's item, whose replay is the stock entry's draw (an item past the originals
// takes no fast path). Room first, as nhSharpBegin's.
static NX_M0B_COLD bool nhArtBegin(NxState* nx) {
    if (nxMagicKeep == 0u) return false;
    if (nx->grpOpen != 0u || !nxRoomFor(nx, NX_ROOM_CMDS(true, nx, 1u) + 1u, 16u, 0u) || nx->onApp == 0u) {
        NX_SHARP_COUNT(declined);
        return false;
    }
    NX_SHARP_COUNT(draws);
    nx->sharpPass = NX_KEEP_ART;
    return true;
}

static NX_M0B_COLD void nhArtEnd(NxState* nx, Renderer* r, int32_t item, uint32_t from, uint32_t gen) {
    nx->sharpPass = 0u;
    if (nx->sliceGen != gen || nx->cmdN == from) return; // (stock sync or a culled draw)
    int32_t art = CtrMagic_tagReplayItem(r, item);
    for (uint32_t ci = from; ci < nx->cmdN; ci++) {
        NxCmd* cmd = &nx->cmds[ci];
        if ((cmd->op == NX_OP_SPRITE || cmd->op == NX_OP_PLAIN_BATCH) && cmd->tpag == item) cmd->tpag = art;
    }
    CtrNeonX_clearUtkRun(); // (a run's later positions would be recorded under the plain item)
}

static NX_M0B_COLD void nhSharpEnd(NxState* nx) {
    nx->sharpPass = 0u;
    // A culled draw leaves nothing behind: its SET, still the last command, goes (alone it would be a slice to replay).
    if (nx->sharpLast != 0u && nx->sharpLast == nx->cmdN && nx->grpOpen == 0u) {
        uint32_t ci = --nx->cmdN, back = nx->cmds[ci].u0;
        if (nx->useBuckets) {
            for (uint32_t b = 0; b < NX_BUCKETS_N; b++) nx->bucketN[b]--; // (a state command is in every bucket)
        }
        nx->sharpLast = back != 0u ? ci - back + 1u : 0u;
        NX_SHARP_COUNT(empty);
    }
    if (nx->sharpLast != 0u) nhSharpClose(nx);
    CtrNeonX_clearUtkRun(); // (a run's later positions would be recorded past the CLOSE)
}

static NX_M0B_COLD void nxRecordPanelFill(NxState* nx, uint8_t panels, uint32_t color, float alpha) {
    nhEnsureNotGroup(nx, m0bState);
    uint32_t ci = nx->cmdN++;
    alpha = alpha > 1.0f ? 1.0f : (alpha < 0.0f ? 0.0f : alpha);
    nx->cmds[ci] = (NxCmd) { .op = NX_OP_FILL_PANEL, .mask = panels, .color = color, .h = alpha };
    nx->fillPanels |= panels;
    if (alpha >= 1.0f) nx->hasOpaqueCover = 1u;
    nxBucketPush(nx, ci, NX_OP_FILL_PANEL, panels, 0u);
    if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.coverFills++;
}

NX_M0B_INL void nxLand(const Instance* inst);

// The group copies' camera sets (a fade split's custom ones), added after any drain the run made, so that they are the
// slice's: all of them or none (the room nxRoomFor and the run's reserve hold leaves none to refuse).
static NX_M0B_COLD bool nhGroupCopies(NxState* nx, NxFadeSplit* fs) {
    uint32_t sets = nx->customSetN, cams = nx->extraCamN;
    for (uint32_t k = 0; k < fs->count; k++) {
        uint8_t tg = fs->pm->fadeIsCust[k] ? nxAddCustomSet(nx, &fs->pm->cust[k], 1u) : fs->pm->fadeBit[k];
        if (tg == 0u) {
            nx->customSetN = sets, nx->extraCamN = cams;
            return false;
        }
        fs->tag[k] = tg;
        fs->mul[k] = fs->pm->fadeMul[k];
    }
    return true;
}

// A group draw's one credit: its place seen, its ask's landing.
static NX_M0B_COLD void nhGroupCredit(NxState* nx, const NxFadeSplit* fs) {
    nxMarkSeen(m0bTc, fs->place, 1u);
    nxLand(fs->land);
    if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; }
}

// A draw's one admission to the slice's single group-target run (fs: the split its lookup asked, credited here;
// nullptr for a routed draw, which its caller commits after a nonzero answer). Returns: 1 = ready to emit mask=0x40u
// cmd into NX_BUCKET_GROUP, 2 = culled outside grpClip (its other copies recorded and credited), 0 = refused before
// any credit or commit (the cameras' draw). In order: the recorded state's tests, the cull, the drain a second run or
// room makes, then at a run's opening its one preparation (CtrNeonX_groupPrepare: the target held clean, made after
// that drain), the copies' camera sets, the run, the credit. An extension of the open run makes no clear. The run's
// closing copies' room (COMPOSE_MAX_GROUP commands and camera sets) is held from here to its close (nxRoomFor's gres).
static NX_M0B_COLD uint32_t nhBeginOrExtendGroup(NxState* nx, const M0b* m, uint8_t gmask, const int16_t pclip[4],
                                                 float bLeft, float bTop, float bRight, float bBot, bool hasBox,
                                                 uint32_t needCmd, uint32_t needAux, uint32_t needText, NxFadeSplit* fs) {
    if (!nx->useBuckets || !nx->curState.plainWorld || !nx->curState.blendEnable ||
        nx->curState.blendMode != bm_normal || nx->curState.alphaTestEnable || nx->curState.fogEnable ||
        nx->curState.colorWriteMask != 0x0Fu) {
        return 0u;
    }
    const ComposeFrame* f = &m->frame;
    int32_t topLim = f->groupTop < 0 ? (int32_t) f->groupTop : 0;
    int32_t cl0 = pclip[0] < 0 ? 0 : pclip[0];
    int32_t cl1 = pclip[1] < topLim ? topLim : pclip[1];
    int32_t cl2 = pclip[2] > 320 ? 320 : pclip[2];
    int32_t cl3 = pclip[3] > 240 ? 240 : pclip[3];
    if (cl0 >= cl2 || cl1 >= cl3) goto culled;

    int32_t px0 = cl0, py0 = cl1, px1 = cl2, py1 = cl3;
    if (hasBox) {
        float fx0 = floorf((bLeft - f->viewX) * f->icx) - 1.0f;
        float fy0 = floorf((bTop - f->viewY) * f->icy) - 1.0f;
        float fx1 = ceilf((bRight - f->viewX) * f->icx) + 1.0f;
        float fy1 = ceilf((bBot - f->viewY) * f->icy) + 1.0f;
        if (fx0 > (float) px0) px0 = fx0 > 32767.0f ? 32767 : (int32_t) fx0;
        if (fy0 > (float) py0) py0 = fy0 > 32767.0f ? 32767 : (int32_t) fy0;
        if (fx1 < (float) px1) px1 = fx1 < -32768.0f ? -32768 : (int32_t) fx1;
        if (fy1 < (float) py1) py1 = fy1 < -32768.0f ? -32768 : (int32_t) fy1;
        if (px0 >= px1 || py0 >= py1) goto culled;
    }

    int16_t normClip[4] = { (int16_t) cl0, (int16_t) cl1, (int16_t) cl2, (int16_t) cl3 };
    uint32_t sets = fs != nullptr ? fs->count : 0u;
    if (nx->grpOpen && (nx->grpMask != gmask || memcmp(nx->grpClip, normClip, sizeof(normClip)) != 0)) {
        nhCloseGroupRun(nx, m);
    }
    if (nx->grpClosed ||
        nx->cmdN + needCmd + COMPOSE_MAX_GROUP + 1u + NX_SHARP_RESERVE(nx) > NX_MAX_CMDS ||
        nx->auxN + needAux > NX_MAX_AUX ||
        nx->textN + needText > NX_MAX_TEXT ||
        nx->customSetN + sets + COMPOSE_MAX_GROUP + 2u > NX_MAX_CUSTOM_SET ||
        nx->extraCamN + sets + COMPOSE_MAX_GROUP + 2u > NX_MAX_EXTRA_CAMS) {
        if (nx->sharpPass != 0u) return 0u;
        nxFlushNow(nx, false, 0);
        if (needCmd + COMPOSE_MAX_GROUP + 1u > NX_MAX_CMDS || needAux > NX_MAX_AUX || needText > NX_MAX_TEXT) {
            return 0u;
        }
    }
    if (!nx->grpOpen && !CtrNeonX_groupPrepare(nx->renderer)) return 0u;
    if (fs != nullptr && !nhGroupCopies(nx, fs)) return 0u;
    if (!nx->grpOpen) {
        nx->hasGroup = 1u;
        nx->grpOpen = 1u;
        nx->grpMask = gmask;
        memcpy(nx->grpClip, normClip, sizeof(normClip));
        nx->grpBox[0] = (int16_t) px0; nx->grpBox[1] = (int16_t) py0;
        nx->grpBox[2] = (int16_t) px1; nx->grpBox[3] = (int16_t) py1;
        nx->grpRows[0] = f->groupTop;
        nx->grpRows[1] = 240;
    } else {
        if ((int16_t) px0 < nx->grpBox[0]) nx->grpBox[0] = (int16_t) px0;
        if ((int16_t) py0 < nx->grpBox[1]) nx->grpBox[1] = (int16_t) py0;
        if ((int16_t) px1 > nx->grpBox[2]) nx->grpBox[2] = (int16_t) px1;
        if ((int16_t) py1 > nx->grpBox[3]) nx->grpBox[3] = (int16_t) py1;
    }
    if (fs != nullptr) nhGroupCredit(nx, fs);
    return 1u;
culled: // (nothing for the target: no run, drain or clear; the other copies only)
    if (fs != nullptr) {
        if (!nhGroupCopies(nx, fs)) return 0u;
        nhGroupCredit(nx, fs);
    }
    return 2u;
}

// The slice's drain in the frame's contract (nxFlushNow picks it): the reader form (rb, nxFlushNowEx) replays the logical
// prefix first when syncLogical asks it; the ordinary form has no reader state to keep.
NX_M0B_INL void nxFlushBody(NxState* nx, bool isSync, uint32_t syncWhy, bool syncLogical, const bool rb) {
    if (nx == nullptr || !nx->active || nx->inFlush) return;
    nx->tileRunOpen = 0u;
    M0b* m = m0bState;
    if (nx->grpOpen && m != nullptr) nhCloseGroupRun(nx, m);
    if (__builtin_expect(nx->sharpLast != 0u, 0)) nhSharpClose(nx);
    bool needLogical = syncLogical && NX_RB_ARMED(rb, nx) && nx->logicalCleared != 0u &&
                       nx->logicalFault == 0u && nx->onApp != 0u &&
                       (nx->cmdN != 0u || nx->logicalMaterialized == 0u);
    if (nx->cmdN == 0u && !needLogical) {
        nx->hasGroup = nx->grpOpen = nx->grpClosed = nx->grpMask = 0;
        if (rb && nx->logicalSkipDirty != 0u) {
            memset(nx->logicalSkip, 0, sizeof(nx->logicalSkip));
            nx->logicalSkipDirty = 0u;
        }
        return;
    }
    M0bTc* t = m0bTc;
    if (t == nullptr || m == nullptr || nx->renderer == nullptr) {
        nx->cmdN = 0;
        nx->retireN = 0;
        nx->hasGroup = nx->grpOpen = nx->grpClosed = nx->grpMask = 0;
        if (rb && nx->logicalSkipDirty != 0u) {
            memset(nx->logicalSkip, 0, sizeof(nx->logicalSkip));
            nx->logicalSkipDirty = 0u;
        }
        return;
    }
    nx->inFlush = 1;
    NxProf* prof = nx->prof;
    uint64_t t0 = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;
    uint32_t rc0 = 0, re0 = 0, re1 = 0;
    if (__builtin_expect(prof != nullptr && prof->pmuActive == 1, 0)) {
        rc0 = nhPmuRead(PERFCOUNTERREG_CORE_CYCLE_COUNTER);
        re0 = nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_0);
        re1 = nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_1);
    }
    if (isSync && (!rb || nx->cmdN != 0u)) { // (only the reader form drains an empty slice: its logical prefix alone)
        nx->stats.syncFlushes++;
        nx->stats.syncWhy[syncWhy < NX_WHY_COUNT ? syncWhy : NX_WHY_CAP]++;
        if (prof) prof->fSyncs++;
    }
    Renderer* r = nx->renderer;
    const ComposeFrame* f = &m->frame;
    NxReplayArgs args;
    args.pair = &t->pair;
    args.cmds = nx->cmds;
    args.cmdN = nx->cmdN;
    args.aux = nx->aux;
    args.text = nx->text;
    args.extraCams = nx->extraCams;
    args.customSets = nx->customSets;
    args.initState = &nx->initState;
    args.endState = &nx->curState;
    args.endFont = r->drawFont;
    args.endHalign = r->drawHalign;
    args.endValign = r->drawValign;
    args.endDrawColor = r->drawColor;
    args.endDrawAlpha = r->drawAlpha;
    args.viewX = f->viewX;
    args.viewY = f->viewY;
    args.viewW = f->viewR - f->viewX;
    args.viewH = f->viewB - f->viewY;
    args.cx = f->cx;
    args.cy = f->cy;
    args.icx = f->icx;
    args.icy = f->icy;
    args.flags = CtrNeonX_mask;
    args.endStateDirty = 1;
    args.fillPanels = nx->fillPanels;
    args.glyphBaseIn = nx->glyphBaseIn;
    args.hasCustom = nx->hasCustom;
    args.hasGroup = nx->hasGroup;
    args.extraCamN = (uint8_t) (nx->extraCamN > NX_MAX_EXTRA_CAMS ? NX_MAX_EXTRA_CAMS : nx->extraCamN);
    args.useBuckets = nx->useBuckets;
    args.hasOpaqueCover = nx->hasOpaqueCover;
    args.retire = nx->retire;
    args.retireN = nx->retireN;
    memcpy(args.groupBox, nx->grpBox, sizeof(args.groupBox));
    memcpy(args.groupRows, nx->grpRows, sizeof(args.groupRows));
    for (uint32_t b = 0; b < NX_BUCKETS_N; b++) {
        args.buckets[b] = nx->buckets[b];
        args.bucketN[b] = nx->bucketN[b];
    }
    args.tpagFast = nx->tpagFast;
    args.fontCache = nx->fontCache;
    args.stats = &nx->stats;
    args.term = nx->term;
    // Restore renderer->base shadow fields to actual GPU state before replay so
    // CtrNeonX_captureState reads true GPU values and ctrGpuSetTexFilter/ctrSetMatrix don't early-out.
    args.prof = prof != nullptr ? &prof->rep : nullptr;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    args.pixgridRuns = nhPixgridRuns;
#else
    args.pixgridRuns = nullptr;
#endif
    args.asrMask = NH_ASR_ALL & ~CtrAsr_spikeOff;
#ifndef CTRPORT_M0B_T1
    args.asrStats = &nxAsrStats;
#else
    args.asrStats = nullptr;
#endif
    r->texFilter = nx->initState.texFilter;
    r->blendFactors = nx->initState.blendFactors;
    r->gmlMatrices[MATRIX_WORLD] = nx->initState.world;
    if (__builtin_expect(needLogical, 0)) {
        // Fork A: the logical prefix first, from the slice's start state, put back to it after (endState initState
        // when the Split slice follows), so the Split replay below finds the renderer as an ordinary drain would. A
        // refused or faulted logical replay draws nothing a read takes: logicalFault fails every later read closed.
        args.logicalSkip = nullptr; // (the Split pass skips nothing; the logical pass's bits ride on logArgs alone)
        NxReplayArgs logArgs = args;
        logArgs.logicalSkip = nx->logicalSkipDirty != 0u ? nx->logicalSkip : nullptr;
        logArgs.endState = (nx->cmdN != 0u) ? &nx->initState : &nx->curState;
        logArgs.stats = nullptr;
        logArgs.prof = nullptr;
        logArgs.asrStats = nullptr;
        NxLogicalArgs largs;
        largs.materialized = nx->logicalMaterialized;
        largs.clearValid = nx->logicalCleared;
        largs.pad[0] = largs.pad[1] = 0u;
        largs.clearColor = nx->logicalClearColor;
        largs.clearAlpha = nx->logicalClearAlpha;
        uint32_t lres = CtrNeonX_replayLogical(r, nx->inner, &logArgs, &largs);
        if (lres == NX_REPLAY_OK) {
            nx->logicalMaterialized = 1u;
        } else {
            nxLogicalMirrorFail(nx, lres);
        }
        r->texFilter = nx->initState.texFilter;
        r->blendFactors = nx->initState.blendFactors;
        r->gmlMatrices[MATRIX_WORLD] = nx->initState.world;
    }
    // The slice's one commit or fallback (CtrNeonX_replay's preflight; an empty slice is a commit).
    if (__builtin_expect(CtrNeonX_replay(r, nx->inner, &args), 1)) {
        r->texFilter = nx->curState.texFilter;
        r->blendFactors = nx->curState.blendFactors;
        r->gmlMatrices[MATRIX_WORLD] = nx->curState.world;
    } else {
        // (refused by CtrNeonX_replay's check before drawing any of it, unreachable while every record waits for
        // CtrNeonX_replayReady and every change to it is a drain: none of it drawn, never retried. The renderer keeps
        // the state it had (its shadows hold the slice's start, set above), and nothing records, nor do the getters
        // read the recorded state, until a sync or a view finds a replay could draw and reads its state again
        // (nxAfterSync, nxBeginView). Counted; no log line: the release's T1 codes keep the base inventory,
        // test_m0b_labkeys. A logical prefix holding this slice no longer matches what the cameras drew: any later
        // read fails closed.)
        nx->stats.replayRefused++;
        nx->onApp = 0;
        if (NX_RB_ARMED(rb, nx)) nxLogicalMirrorFail(nx, NX_REPLAY_UNREADY);
    }
    if (prof && (!rb || nx->cmdN != 0u)) {
        uint64_t dt = svcGetSystemTick() - t0;
        if (isSync) { prof->sumSyncFlush += dt; prof->fSync += dt; }
        else { prof->sumReplay += dt; prof->fReplay += dt; }
        if (prof->pmuActive == 1) {
            prof->sumRepCyc += (uint32_t) (nhPmuRead(PERFCOUNTERREG_CORE_CYCLE_COUNTER) - rc0);
            prof->sumRepEv0 += (uint32_t) (nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_0) - re0);
            prof->sumRepEv1 += (uint32_t) (nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_1) - re1);
        }
        prof->fCmds += nx->cmdN;
    }
    if (nx->cmdN > nx->stats.cmdsMax) nx->stats.cmdsMax = nx->cmdN;
    nx->cmdN = 0;
    nx->retireN = 0;
    nx->auxN = 0;
    nx->textN = 0;
    nx->extraCamN = 0;
    nx->customSetN = 0;
    // (nx->term stays: a draw admitted before a drain for room records after it under the same entries; a change of
    // entry drains first, NX_TERM_USE, and the frame's begin clears them)
    nx->fillPanels = 0;
    nx->glyphBaseIn = 0;
    nx->hasCustom = 0;
    nx->hasGroup = 0;
    nx->hasOpaqueCover = 0;
    nx->grpOpen = 0;
    nx->grpClosed = 0;
    nx->grpMask = 0;
    if (rb && nx->logicalSkipDirty != 0u) {
        memset(nx->logicalSkip, 0, sizeof(nx->logicalSkip));
        nx->logicalSkipDirty = 0u;
    }
    if (nx->useBuckets) {
        for (uint32_t b = 0; b < NX_BUCKETS_N; b++) nx->bucketN[b] = 0;
    }
    nx->sliceGen++;
    if (__builtin_expect(nx->sliceGen == 0, 0)) {
        nx->sliceGen = 1;
    }
    // admitItem packs SOUL into the low bit; its generation repeats after half of sliceGen's period.
    if (__builtin_expect(nx->sliceGen == 1u || nx->sliceGen == 0x80000000u, 0)) {
        memset(nx->admitItem, 0, sizeof(nx->admitItem));
    }
    nx->initState = nx->curState;
    nx->inFlush = 0;
}

static NX_M0B_COLD void nxFlushNowEx(NxState* nx, bool isSync, uint32_t syncWhy, bool syncLogical) {
    nxFlushBody(nx, isSync, syncWhy, syncLogical, true);
}

static NX_M0B_COLD void nxFlushNow(NxState* nx, bool isSync, uint32_t syncWhy) {
    if (__builtin_expect(nx != nullptr && nx->rbSel != 0u, 0)) nxFlushNowEx(nx, isSync, syncWhy, true);
    else nxFlushBody(nx, isSync, syncWhy, false, false);
}

NX_M0B_INL bool nxMakeRoom(NxState* nx, uint32_t needCmd, uint32_t needAux, uint32_t needText) {
    uint32_t gres = nx->grpOpen ? (uint32_t) COMPOSE_MAX_GROUP : 0u;
    uint32_t lres = nx->logicalArmed ? 2u : 0u;
    if (__builtin_expect(nx->cmdN + needCmd + gres + lres <= NX_MAX_CMDS &&
                         nx->auxN + needAux <= NX_MAX_AUX &&
                         nx->textN + needText <= NX_MAX_TEXT &&
                         (gres == 0u || (nx->customSetN + gres <= NX_MAX_CUSTOM_SET &&
                                         nx->extraCamN + gres <= NX_MAX_EXTRA_CAMS)), 1))
        return true;
    nxFlushNow(nx, true, 0);
    return needCmd + lres <= NX_MAX_CMDS && needAux <= NX_MAX_AUX && needText <= NX_MAX_TEXT;
}

// Whether a placement has a repeat_once piece (the "down once" mode: Omega's knife and book attacks' sprites).
static NX_M0B_COLD bool nxPlaceRepeatsOnce(const ComposeFrame* f, uint8_t place) {
    if (place >= f->placementCount) return false;
    const ComposePlacement* pl = &f->placements[place];
    uint32_t end = (uint32_t) pl->first + (uint32_t) pl->count;
    if (end > COMPOSE_MAX_FRAME_PIECES) return true;
    for (uint32_t pi = pl->first; pi < end; pi++)
        if ((f->pieceRepeat[pi] & COMPOSE_REPEAT_ONCE_WORD) != 0) return true;
    return false;
}

// The landing an ask ahead wanted (q.ahead 2: m0bTcLand keeps it in q.landWant), published once the draw is recorded.
// A refused draw publishes nothing: the cameras' own call asks again and lands it there, as the cameras alone would.
NX_M0B_INL void nxLand(const Instance* inst) {
    if (inst == nullptr || CtrM0b_landed(inst)) return;
    CtrM0b_land((Instance*) inst);
    if (m0bState != nullptr) m0bState->landed++;
}

#if defined(CTRPORT_STRIPFRONT) // (its one caller's build: New has no strip run)
// A rule-cache store made ahead of the run it answers being proved whole (nxTryStrips), taken back if the run is
// refused, so the cameras' own first call finds the caches as they were. The slot is m0bTcCacheStore's own (keep the
// two in step).
typedef struct {
    void* at;
    uint32_t size, stores;
    union { M0bTcObjCache o; M0bTcKeyCache k; } was;
} NxCacheUndo;
static NX_M0B_COLD void nxCacheStore(M0bTc* t, const ComposeSite* site, uint8_t mask, uint8_t keep, uint8_t place,
                                     NxCacheUndo* u) {
    u->stores = t->stores;
    if ((keep & TWOCAM_KEEP_OBJWIDE) != 0) {
        uint32_t oc = m0bTcObjCall(site->object, site->event, site->call);
        M0bTcObjCache* oe = &t->objCache[(oc ^ (oc >> 7) ^ (oc >> 14)) & (M0B_TC_OBJ_SLOTS - 1u)];
        u->at = oe; u->size = sizeof(*oe); u->was.o = *oe;
    } else {
        uint32_t key = Compose_siteKey(site);
        M0bTcKeyCache* ke = &t->keyCache[(site->object ^ key ^ (key >> 16)) & (M0B_TC_KEY_SLOTS - 1u)];
        u->at = ke; u->size = sizeof(*ke); u->was.k = *ke;
    }
    m0bTcCacheStore(t, site, mask, keep, place);
}
NX_M0B_INL void nxCacheUndo(M0bTc* t, const NxCacheUndo* u) {
    if (u->at == nullptr) return;
    memcpy(u->at, &u->was, u->size);
    t->stores = u->stores;
}
#endif

// Resolve draw placement mask for a deferred command (step 5 and, past every refusal, step 6's credit) via
// TwoCam_askDraw, and populate objRule / siteRule / placeMap[32]. q: the draw's query as the stock camera entry builds
// it (its call, kind, geometry, bounds kind, reach and alpha: nxResolveSpriteAsk for a sprite, the entry itself for
// the rest), asked ahead here (q->ahead 2: the spec counts nothing).
// Returns:
//   1..0x7F : base camera mask
//   0x80..BF: customSet index (mask & 0x3F)
//   0xFC    : fadeMixed split encoded in *outFade (NH_DEFER_FADE with NX_ALLOW_FADE)
//   0xFF    : culled (place=none, draw nothing)
//   0xFE    : the cameras' own call (*outWhy): nothing was credited or stored
//   If *outFillMask != 0, emit one NX_OP_FILL_PANEL on those panels (NX_ALLOW_FILL, tag 0xFF).
//   *outAlphaMul < 1: a uniform per-camera fade (NX_ALLOW_FADE only).
// The caller made room first (nxRoomFor), so the custom camera sets below always fit.

// A placement with a GATED or LANDS piece answers each draw by its instance's landed bit (twocamspec's latch: the
// waiting cameras drop out until it lands). Such a draw's mask is its own, whatever keep it carries (a landing draw's
// and an unkeyed one's is TWOCAM_KEEP_NONE), never the placement's: placeMap holds it only as the eager latch (kind 7).
NX_M0B_INL bool nxPlaceWaits(const ComposeFrame* f, uint32_t place) {
    const ComposePlacement* pl = &f->placements[place];
    uint32_t end = (uint32_t) pl->first + (uint32_t) pl->count;
    if (end > COMPOSE_MAX_FRAME_PIECES) return true;
    for (uint32_t k = pl->first; k < end; k++)
        if ((f->pieces[k].flags & (COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS)) != 0) return true;
    return false;
}

// The spec seats a fill wherever there is a free slot. Only its effective panel and clip are authoritative.
static NX_M0B_COLD uint8_t nxFullFillPanels(const Renderer* r, const TwoCamPair* pair, const TwoCamDrawAnswer* a,
                                          uint32_t mask) {
    uint8_t panels = 0;
    for (; mask != 0; mask &= mask - 1u) {
        uint32_t i = (uint32_t) __builtin_ctz(mask);
        uint32_t bit = 1u << i;
        const TwoCamCamera* cam = &pair->cam[i];
        uint32_t panel = (a->moved & bit) != 0 ? a->panel[i] : cam->panel;
        const int16_t* clip = (a->clipped & bit) != 0 ? a->clip[i] : cam->clip;
        int16_t whole[4];
        if ((!cam->on && ((a->moved & a->clipped & bit) == 0)) ||
            a->alpha[i] != 255u || a->extend[i] != COMPOSE_EXTEND_NONE ||
            !CtrNeonX_panelClip(r, panel, whole) || memcmp(whole, clip, sizeof(whole)) != 0 ||
            (panels & (1u << panel)) != 0) return 0;
        panels |= (uint8_t) (1u << panel);
    }
    return panels;
}

static NX_M0B_COLD bool nhCamsShareSpace(const TwoCamCamera* cams, uint32_t camN, uint8_t mask);

// A text's ink as the cameras' own call gives it (m0bTcInkOf: the rows its lines, scale and alignment reach), which
// picks a dual camera's put. An empty string has no rows and draws nothing: ink no side passes, as dpTwocamPut's.
static NX_M0B_COLD uint32_t nhGlyphInk(const M0bTcDraw* q, float* b) {
    b[0] = b[1] = 1.0e30f;
    b[2] = b[3] = -1.0e30f;
    return q->p0 != nullptr && *(const char*) q->p0 == 0 ? 15u : m0bTcInkOf(q, b);
}

NX_M0B_INL bool nhGlyphPuts(NxState* nx, M0bTc* t, Renderer* r, const M0bTcDraw* q, uint8_t mask) {
    // Stock submits a batch to every put before the next batch; replay can switch puts between glyph commands.
    uint32_t n = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    if (nhCamsShareSpace(t->pair.cam, n, mask)) return false;
    float b[4];
    uint32_t ink = (m0bTcDual(t, r) & mask) != 0u ? nhGlyphInk(q, b) : 0u;
    return CtrNeonX_glyphPuts(r, mask, ink, b, &nx->glyphIn);
}

// A text answer moved or clipped on one camera (plain otherwise: no route, fill, fade or extend), laid out once under
// a custom set of that camera as the composer moves it, when its put for the text's ink is a nonempty corner put
// inside its target (CtrNeonX_glyphPutCam: the put the replay binds). One camera only: the stock entry
// draws such an answer as pieces, one call a piece, so one piece is one call, the layout's own. The logical pass
// replays the record as the frame's fixed target (no camera). 0: refused (the cameras' own call), the custom set pool
// full included.
static NX_M0B_COLD uint8_t nhGlyphMoved(NxState* nx, M0bTc* t, Renderer* r, const M0bTcDraw* q, const TwoCamDrawAnswer* a,
                                        uint8_t mask, uint32_t cams) {
    if ((mask & (mask - 1u)) != 0u) return 0u;
    uint32_t i = (uint32_t) __builtin_ctz(mask);
    if (i >= cams) return 0u;
    TwoCamCamera c = t->pair.cam[i];
    if ((a->moved >> i & 1u) != 0) { c.panel = a->panel[i]; c.dx = a->dx[i]; c.dy = a->dy[i]; }
    if ((a->clipped >> i & 1u) != 0) memcpy(c.clip, a->clip[i], sizeof(c.clip));
    c.on = c.clip[0] < c.clip[2] && c.clip[1] < c.clip[3];
    float b[4];
    uint32_t ink = nhGlyphInk(q, b);
    if (!c.on || !CtrNeonX_glyphPutCam(r, &c, ink, b, &nx->glyphIn)) return 0u;
    uint32_t before = nx->customSetN;
    uint8_t tag = nxAddCustomSet(nx, &c, 1u);
    nx->glyphNewSet = nx->customSetN != before;
    return tag;
}

static NX_M0B_COLD uint8_t nxResolveSlowEx(NxState* nx, M0bTc* t, M0b* m, Renderer* r, M0bTcDraw* q, uint32_t allow,
                                           bool canCacheObj, uint16_t obj, uint8_t* outFillMask, float* outAlphaMul,
                                           NxFadeSplit* outFade, uint32_t* outWhy, uint32_t callBucket) {
    NxProf* prof = nx->prof;
    const Instance* landInst = nullptr;
    uint64_t t0 = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;
    const uint8_t call = q->call;
    *outFillMask = 0u;
    *outAlphaMul = 1.0f;
    *outWhy = NX_WHY_ROUTE;
    if (outFade != nullptr) outFade->count = 0;
    uint32_t flagsMask = CtrNeonX_mask;
    uint8_t ret = 0xFEu;
    if ((flagsMask & NX_STAT_LOG) != 0) nx->stats.ruleMisses++;
    uint16_t curObj = (canCacheObj && obj < NX_MAX_OBJS) ? obj : nhCurObj(r);
    if (prof) {
        prof->fMisses++;
        prof->missCallCnt[callBucket & 7u]++;
        if (curObj < NX_MAX_OBJS) prof->objMiss[curObj]++;
    }
    bool excFix = (flagsMask & NH_EXC_FIX) != 0u;

    // An excursion-tracked object's ask reads its excursion operand, which notes and marks once a draw (m0bExcBefore):
    // such a draw is the cameras' own from the start, before any ask (a superset of m0bTcExcursion's own test).
    const Instance* own = nxOwner(r);
    if (__builtin_expect(m->excOn, 0) && m0bLingerNow == nullptr && own != nullptr && own->objectIndex >= 0 &&
        own->objectIndex < COMPOSE_MAX_OBJECTS) {
        uint32_t oi = (uint32_t) own->objectIndex;
        if ((m->sited[oi / 32u] >> (oi % 32u) & 1u) != 0 || m0bTcExcTracked(m, m0bSiteOf(m, own))) {
            *outWhy = NX_WHY_EXC;
            goto done;
        }
    }

    // Ask TwoCam_askDraw directly, ahead: the spec counts nothing, and the placement is credited below only when the
    // draw is recorded (one credit a draw, as the cached answers' own).
    q->ahead = 2;
    // (NX_ASKED: nxReactAsk made this ask's answer and counters into t->answer already)
    const TwoCamDrawAnswer* a = (allow & NX_ASKED) != 0u ? &t->answer : TwoCam_askDraw(&t->pair, m0bTcSite, q, &t->answer);
    if (q->landWant) landInst = m0bTcInst(q);
    uint8_t place = a->reserved2[1];
    uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    uint8_t mask = (uint8_t) (a->mask & ((1u << cams) - 1u));
    if (__builtin_expect((allow & NX_ALLOW_GLYPHS) != 0u, 0)) {
        // The stock entry makes the call once only for a plain answer (m0bTcAnswer's ONCE: no route, fill, move,
        // clip, fade or extend, the frame's own cameras), under the set of those cameras' puts. Decided here, before
        // any rule, custom set, landing or credit: a refusal is the cameras' own call. A plain answer moved or clipped
        // on one camera is the stock entry's one piece and one call: laid out once under that camera alone
        // (nhGlyphMoved); moved on more cameras, or any put that is not a nonempty corner put, it is refused.
        bool moved = ((a->moved | a->clipped) & mask) != 0;
        bool plain = a->route == 0 && q->excFault == 0 && !q->landWant && (a->fill & mask) == 0 &&
                     (mask & nx->allMask) == mask && !nx->grpOpen;
        for (uint32_t i = 0; plain && i < cams; i++)
            plain = (mask >> i & 1u) == 0 || (a->alpha[i] == 255u && a->extend[i] == COMPOSE_EXTEND_NONE);
        if (__builtin_expect(moved, 0)) {
            uint8_t ctag = plain && nxSrMode == NX_SR_ON ? nhGlyphMoved(nx, t, r, q, a, mask, cams) : 0u;
            if (ctag == 0u) {
                if (plain) NX_SR_COUNT(refused);
                *outWhy = NX_WHY_HOOK;
                goto done;
            }
            nx->glyphPlace = place;
            ret = ctag;
            goto done;
        }
        if (!plain || (mask != 0 && !nhGlyphPuts(nx, t, r, q, mask))) {
            *outWhy = NX_WHY_HOOK;
            goto done;
        }
        if (mask == 0) { // (M0B_TC_NONE: the stock entry makes no call)
            nxMarkSeen(t, place, 1u);
            ret = 0xFFu;
            goto done;
        }
        nx->glyphPlace = place;
        ret = mask;
        goto done;
    }
    const bool plainOnly = (allow & NX_ADMIT_PLAIN_ONLY) != 0u;
    bool useV2 = (flagsMask & (NH_RULE_V2 | NH_RULE_V3)) != 0;
    uint32_t rgen = useV2 ? nx->topoGen : nx->ruleGen;

    // A repeat_once placement (Omega's knife and book attacks): the composer draws each REPEAT piece as its listed
    // copies (Compose_repeatCopies: each copy's rows, the piece's clip cut to them, its offset and alpha;
    // m0bRuleRepeatCopy), which no camera mask says. Refused here, before any credit or landing. G307's sync records
    // each copy (nxRecordOmegaRepeat, no credit); elsewhere the cameras' own call asks, counts and draws them (review
    // M1). A site whose keep says it always gets this answer keeps the refusal (NX_OR_REPEAT_ONCE): no ask next draw.
    if (a->route != 0 && call == COMPOSE_CALL_SPRITE && nxPlaceRepeatsOnce(&m->frame, place)) {
        *outWhy = NX_WHY_REPEAT;
        uint8_t rkf = a->reserved2[0];
        if (canCacheObj && obj < NX_MAX_OBJS && (flagsMask & NX_OBJ_PERSIST) != 0 &&
            !m0bTcExcTracked(m, obj) && (rkf & TWOCAM_KEEP_REFLECT) == 0 &&
            ((rkf & TWOCAM_KEEP_OBJWIDE) != 0 || (rkf & 3u) == TWOCAM_KEEP_SITE)) {
            if ((rkf & TWOCAM_KEEP_OBJWIDE) != 0) {
                NxObjRule* rule = &nx->objRule[obj];
                rule->kind = NX_OR_REPEAT_ONCE;
                rule->place0 = place; rule->flags = 8u;
                nx->objGen[obj] = rgen;
            } else {
                uint32_t sk = Compose_siteKey(&t->lastSite);
                NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
                sr->gen = rgen; sr->key = sk; sr->obj = obj;
                sr->kind = NX_OR_REPEAT_ONCE;
                sr->place0 = place; sr->flags = 8u;
            }
        }
        goto done; // (ret 0xFE: nothing credited, landed or recorded)
    }

    if (a->route != 0) {
        if (!plainOnly && (flagsMask & (NH_DEFER_GROUP | NH_RULE_V3B)) == (NH_DEFER_GROUP | NH_RULE_V3B) &&
            outFade != nullptr && q->excE == nullptr && place < COMPOSE_MAX_PLACEMENTS) {
            NxPlaceMap* gpm = &nx->placeMap[place];
            if (gpm->placeGen == nx->placeGen && gpm->kind == 6u) {
                uint8_t gt = nhLookupPlaceSlow(nx, t, gpm, place, outAlphaMul, outFade);
                if (gt == 0xFBu) {
                    ret = 0xFBu;
                    goto done;
                }
            }
        }
        goto done;
    }

    // Solid authored fills only. A clip override can describe the whole panel, but a partial, faded,
    // extended, texel or mixed answer goes through the full entry before seen/landing credit.
    uint8_t fillMask = (uint8_t) (a->fill & mask);
    if (fillMask != 0) {
        *outWhy = NX_WHY_FILL;
        if (plainOnly) goto done;
        nx->fillMixed = (allow & NX_ALLOW_FILL) != 0 && mask != fillMask;
        // (q->kind: the one entry that may record a fill is a filled rectangle, whose box is its two corners)
        if ((allow & NX_ALLOW_FILL) != 0 && mask == fillMask && q->kind == M0B_TC_G_RECT && nx->curState.plainWorld) {
            *outFillMask = nxFullFillPanels(r, &t->pair, a, mask);
            if (*outFillMask != 0) {
                nxMarkSeen(t, place, 1u);
                ret = 0xFFu;
            }
        }
        goto done;
    }

    bool extend = false;
    int32_t fadeVal = -1;
    bool fadeMixed = false;
    for (uint32_t i = 0; i < cams; i++) {
        if ((mask >> i & 1u) == 0) continue;
        if (a->extend[i] != COMPOSE_EXTEND_NONE) extend = true;
        int32_t av = (int32_t) a->alpha[i];
        if (fadeVal < 0) fadeVal = av;
        else if (fadeVal != av) fadeMixed = true;
    }
    if (extend) { *outWhy = NX_WHY_EXTEND; goto done; }

    // The vine asks with an expanded box, not the stock draw's box. Never keep that answer in the stock caches.
    // Refuse before a fade or custom set can publish a placement/landing; the stock call will ask on its own.
    if (plainOnly) {
        if (fadeMixed) { *outWhy = NX_WHY_FADE; goto done; }
        if (((a->moved | a->clipped) & mask) != 0u || (mask & nx->allMask) != mask) goto done;
        if (fadeVal >= 0 && fadeVal < 255) *outAlphaMul = (float) fadeVal * (1.0f / 255.0f);
        nxMarkSeen(t, place, 1u);
        ret = mask != 0u ? mask : 0xFFu;
        goto done;
    }

    uint8_t kf = a->reserved2[0];
    bool isLatch = (kf & TWOCAM_KEEP_UNLANDED) != 0 || (kf & 3u) == TWOCAM_KEEP_LANDED;
    // placeMap[place] from this draw's answer: a placement's own answer only (not a latch's draw, see nxPlaceWaits)
    bool mapPlace = useV2 && !isLatch && place < COMPOSE_MAX_PLACEMENTS && place < m->frame.placementCount &&
                    !nxPlaceWaits(&m->frame, place);
    bool tracked = false; // (an excursion-tracked draw never gets here: see the top)
    bool faded = (fadeVal >= 0 && fadeVal < 255);
    if ((fadeMixed || faded) && (allow & NX_ALLOW_FADE) == 0) {
        *outWhy = NX_WHY_FADE;
        goto done;
    }

    // NH_DEFER_FADE: split fadeMixed draws into per-camera alpha-scaled deferred commands (no sync flush!).
    if (fadeMixed) {
        if (outFade == nullptr || (flagsMask & NH_DEFER_FADE) == 0) {
            *outWhy = NX_WHY_FADE;
            goto done;
        }
        uint8_t fn = 0;
        TwoCamCamera fcams[TWOCAM_MAX];
        uint8_t fbits[TWOCAM_MAX], fisc[TWOCAM_MAX];
        float fmuls[TWOCAM_MAX];
        for (uint32_t i = 0; i < cams && fn < TWOCAM_MAX; i++) {
            if ((mask >> i & 1u) == 0) continue;
            uint8_t av = a->alpha[i];
            if (av == 0u) continue;
            bool mc = (((a->moved | a->clipped) >> i) & 1u) != 0;
            uint8_t tg;
            if (!mc) {
                tg = (uint8_t) (1u << i);
                fbits[fn] = tg; fisc[fn] = 0u;
            } else {
                TwoCamCamera c = t->pair.cam[i];
                if ((a->moved >> i & 1u) != 0) { c.panel = a->panel[i]; c.dx = a->dx[i]; c.dy = a->dy[i]; }
                if ((a->clipped >> i & 1u) != 0) memcpy(c.clip, a->clip[i], sizeof(c.clip));
                c.on = c.clip[0] < c.clip[2] && c.clip[1] < c.clip[3];
                if (!c.on) continue;
                fcams[fn] = c;
                tg = nxAddCustomSet(nx, &c, 1u); // (fits: nxRoomFor keeps TWOCAM_MAX sets free)
                fbits[fn] = 0u; fisc[fn] = 1u;
            }
            fmuls[fn] = (av == 255u) ? 1.0f : (float) av * (1.0f / 255.0f);
            outFade->tag[fn] = tg;
            outFade->mul[fn] = fmuls[fn];
            fn++;
        }
        nxMarkSeen(t, place, 1u);
        if (mapPlace && fn > 0u) {
            NxPlaceMap* pm = &nx->placeMap[place];
            pm->placeGen = nx->placeGen; pm->sliceGen = 0; pm->kind = 4u; pm->fadeN = fn;
            for (uint32_t k = 0; k < fn; k++) {
                pm->fadeBit[k] = fbits[k]; pm->fadeIsCust[k] = fisc[k]; pm->fadeMul[k] = fmuls[k];
                if (fisc[k]) pm->cust[k] = fcams[k];
            }
        }
        if (fn == 0u) { ret = 0xFFu; goto done; }
        outFade->count = fn;
        if ((flagsMask & NX_STAT_LOG) != 0) nx->stats.fadeSplit++;
        ret = 0xFCu;
        goto done;
    }

    float effMul = faded ? (float) fadeVal * (1.0f / 255.0f) : 1.0f;
    *outAlphaMul = effMul;

    if (mask == 0) {
        nxMarkSeen(t, place, 1u);
        if (mapPlace) {
            NxPlaceMap* pm = &nx->placeMap[place];
            pm->placeGen = nx->placeGen; pm->sliceGen = 0; pm->kind = 3u;
        }
        // Also cache site -> place for culled KEYWIDE sites under NH_RULE_V2!
        if (useV2 && canCacheObj && obj < NX_MAX_OBJS && (flagsMask & NX_OBJ_PERSIST) != 0 &&
            !tracked && !isLatch && (kf & TWOCAM_KEEP_REFLECT) == 0 &&
            m->battle.group != 20 && t->lastSite.event == COMPOSE_EVENT_DRAW &&
            place < COMPOSE_MAX_PLACEMENTS &&
            ((kf & TWOCAM_KEEP_OBJWIDE) != 0 || (kf & 3u) == TWOCAM_KEEP_SITE)) {
            uint8_t rf = (uint8_t) (((kf & TWOCAM_KEEP_STAY) ? 1u : 0u) | ((kf & TWOCAM_KEEP_MARGIN) ? 2u : 0u));
            if (call == COMPOSE_CALL_SPRITE && (kf & TWOCAM_KEEP_OBJWIDE) != 0) {
                NxObjRule* rule = &nx->objRule[obj];
                rule->kind = NX_OR_PLACE; rule->place0 = place; rule->flags = rf | 8u;
                nx->objGen[obj] = nx->topoGen;
            } else {
                uint32_t sk = Compose_siteKey(&t->lastSite);
                NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
                sr->gen = nx->topoGen; sr->key = sk; sr->obj = obj;
                sr->kind = NX_OR_PLACE; sr->place0 = place; sr->flags = rf;
            }
        }
        ret = 0xFFu;
        goto done;
    }

    bool plainMask = ((a->moved | a->clipped) & mask) == 0 && (mask & nx->allMask) == mask;
    bool plainGeom = plainMask && !faded;

    // Build custom camera array once if moved/clipped.
    TwoCamCamera cc[TWOCAM_MAX];
    uint32_t cn = 0;
    if (!plainMask) {
        for (uint32_t i = 0; i < cams && cn < TWOCAM_MAX; i++) {
            if ((mask >> i & 1u) == 0) continue;
            TwoCamCamera c = t->pair.cam[i];
            if ((a->moved >> i & 1u) != 0) { c.panel = a->panel[i]; c.dx = a->dx[i]; c.dy = a->dy[i]; }
            if ((a->clipped >> i & 1u) != 0) memcpy(c.clip, a->clip[i], sizeof(c.clip));
            c.on = c.clip[0] < c.clip[2] && c.clip[1] < c.clip[3];
            if (c.on) cc[cn++] = c;
        }
    }

    uint8_t ctagOut = 0;
    if (!plainMask && cn > 0) ctagOut = nxAddCustomSet(nx, cc, cn); // (fits: nxRoomFor before the ask)

    // Populate placeMap[place] for every non-latch, non-fill, non-extend placement under NH_RULE_V2.
    if (mapPlace) {
        NxPlaceMap* pm = &nx->placeMap[place];
        pm->placeGen = nx->placeGen;
        pm->alphaMul = effMul;
        if (plainMask) {
            pm->kind = 1u; pm->mask = mask; pm->sliceGen = 0;
        } else if (cn > 0) {
            pm->kind = 2u; pm->custN = (uint8_t) cn;
            memcpy(pm->cust, cc, cn * sizeof(TwoCamCamera));
            pm->sliceTag = ctagOut; pm->sliceGen = nx->sliceGen;
        } else {
            pm->kind = 3u; pm->sliceGen = 0;
        }
    }

    // Cache into objRule / siteRule.
    if (canCacheObj && obj < NX_MAX_OBJS && (flagsMask & NX_OBJ_PERSIST) != 0 &&
        !tracked && (kf & TWOCAM_KEEP_REFLECT) == 0 &&
        m->battle.group != 20 && t->lastSite.event == COMPOSE_EVENT_DRAW) {
        bool objWide = (kf & TWOCAM_KEEP_OBJWIDE) != 0;
        bool siteOk = (kf & 3u) == TWOCAM_KEEP_SITE;
        uint32_t sk = Compose_siteKey(&t->lastSite);

        if (useV2 && !isLatch && (objWide || siteOk) && place < COMPOSE_MAX_PLACEMENTS) {
            // Works for SPRITE, RECT, TEXT, PRIMITIVE, SPRITE_PART, plain AND custom cams AND uniform fades!
            uint8_t rf = (uint8_t) (((kf & TWOCAM_KEEP_STAY) ? 1u : 0u) | ((kf & TWOCAM_KEEP_MARGIN) ? 2u : 0u));
            if (call == COMPOSE_CALL_SPRITE && objWide) {
                NxObjRule* rule = &nx->objRule[obj];
                rule->kind = NX_OR_PLACE; rule->place0 = place; rule->flags = rf | 8u;
                nx->objGen[obj] = nx->topoGen;
            } else {
                NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
                sr->gen = nx->topoGen; sr->key = sk; sr->obj = obj;
                sr->kind = NX_OR_PLACE; sr->place0 = place; sr->flags = rf;
            }
        } else if (call == COMPOSE_CALL_SPRITE && !faded) {
            if (isLatch && (kf & TWOCAM_KEEP_MARGIN) == 0 && place < COMPOSE_MAX_PLACEMENTS && TwoCam_latchHook != nullptr) {
                TwoCamLatchInfo info;
                if (TwoCam_latchHook(&t->pair, place, &info) && info.ok != 0 && info.unlandedMask != 0) {
                    if (objWide) {
                        NxObjRule* rule = &nx->objRule[obj];
                        rule->kind = NX_OR_LATCH;
                        rule->mask0 = info.landedMask; rule->mask1 = info.unlandedMask;
                        rule->minLandRow = info.minLandRow; rule->auxGen = nx->custGen;
                        rule->place0 = place; rule->flags = 8u;
                        nx->objGen[obj] = rgen;
                    } else {
                        NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
                        sr->gen = rgen; sr->key = sk; sr->obj = obj;
                        sr->kind = NX_OR_LATCH;
                        sr->mask0 = info.landedMask; sr->mask1 = info.unlandedMask;
                        sr->minLandRow = info.minLandRow; sr->auxGen = nx->custGen;
                        sr->place0 = place; sr->flags = 8u;
                    }
                }
            } else if (!useV2 && !isLatch && plainGeom && (objWide || siteOk)) {
                bool hasStay = (kf & TWOCAM_KEEP_STAY) != 0;
                bool hasMargin = (kf & TWOCAM_KEEP_MARGIN) != 0;
                uint8_t rk = (hasStay || hasMargin) ? NX_OR_FIXED_SAFE_SM : NX_OR_FIXED;
                uint8_t rf = (uint8_t) ((hasStay ? 1u : 0u) | (hasMargin ? 2u : 0u) | 8u);
                if (objWide) {
                    NxObjRule* rule = &nx->objRule[obj];
                    rule->kind = rk; rule->mask0 = mask; rule->place0 = place;
                    rule->marginMask = 0; rule->flags = rf;
                    nx->objGen[obj] = rgen;
                } else {
                    NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
                    sr->gen = rgen; sr->key = sk; sr->obj = obj;
                    sr->kind = rk; sr->mask0 = mask; sr->place0 = place;
                    sr->marginMask = 0; sr->flags = rf;
                }
            } else if (!useV2 && !isLatch && !plainGeom && objWide && cn > 0) {
                uint8_t cslot = nxAllocRuleCust(nx, cc, cn);
                if (cslot != 0xFFu) {
                    bool hasStay = (kf & TWOCAM_KEEP_STAY) != 0;
                    bool hasMargin = (kf & TWOCAM_KEEP_MARGIN) != 0;
                    NxObjRule* rule = &nx->objRule[obj];
                    rule->kind = (hasStay || hasMargin) ? NX_OR_CUSTOM_SAFE_SM : NX_OR_CUSTOM_FIXED;
                    rule->custSlot = cslot; rule->auxGen = nx->custGen;
                    rule->place0 = place; rule->marginMask = 0;
                    rule->flags = (uint8_t) ((hasStay ? 1u : 0u) | (hasMargin ? 2u : 0u) | 8u);
                    nx->objGen[obj] = rgen;
                }
            } else if (!useV2 && !isLatch && kf == 0 && plainGeom && TwoCam_ruleHook != nullptr) {
                TwoCamFastRule fr;
                if (TwoCam_ruleHook(&t->pair, &t->lastSite, &fr)) {
                    if ((fr.kind == TWOCAM_RULE_INSTANCE_ROW || fr.kind == TWOCAM_RULE_CALL_BOUNDS) &&
                        fr.mask[0] != 0 && fr.mask[1] != 0) {
                        uint8_t rk = fr.kind == TWOCAM_RULE_INSTANCE_ROW ? NX_OR_INST_Y : NX_OR_BOUNDS_Y;
                        float l1 = (fr.straddle != 0 && fr.line1 < fr.line0) ? fr.line1 : fr.line0;
                        if (fr.callWide != 0) {
                            NxObjRule* rule = &nx->objRule[obj];
                            rule->kind = rk; rule->line0 = fr.line0; rule->line1 = l1;
                            rule->mask0 = fr.mask[0]; rule->mask1 = fr.mask[1];
                            rule->place0 = fr.place[0]; rule->place1 = fr.place[1];
                            rule->marginMask = fr.marginMask; rule->auxGen = nx->lineGen; rule->flags = 8u;
                            nx->objGen[obj] = rgen;
                        } else {
                            NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
                            sr->gen = rgen; sr->key = sk; sr->obj = obj;
                            sr->kind = rk; sr->line0 = fr.line0; sr->line1 = l1;
                            sr->mask0 = fr.mask[0]; sr->mask1 = fr.mask[1];
                            sr->place0 = fr.place[0]; sr->place1 = fr.place[1];
                            sr->marginMask = fr.marginMask; sr->auxGen = nx->lineGen; sr->flags = 8u;
                        }
                    }
                }
            }
        }
    }

    if (excFix && tracked && canCacheObj && obj < NX_MAX_OBJS && call == COMPOSE_CALL_SPRITE &&
        t->lastSite.event == COMPOSE_EVENT_DRAW && (kf & TWOCAM_KEEP_REFLECT) == 0) {
        m0bTcRuleTryStore(t, &t->lastSite);
    }

    nxMarkSeen(t, place, 1u);
    if (plainMask) { ret = mask; goto done; }
    if (cn == 0) { ret = 0xFFu; goto done; }
    if ((flagsMask & NX_STAT_LOG) != 0) nx->stats.customCmds++;
    ret = ctagOut;

done:
    if (ret == 0xFBu) outFade->land = landInst; // (a group run's landing comes with its credit: nhGroupCredit)
    else if (ret != 0xFEu) nxLand(landInst);
    if (__builtin_expect(prof != nullptr, 0)) {
        uint64_t dt = svcGetSystemTick() - t0;
        if (callBucket == 0u) prof->sumRecMissSpr += dt;
        else prof->sumRecMissOth += dt;
        prof->fRecMiss += dt;
    }
    return ret;
}

// The sprite entry's query on a miss (nxResolveSpriteMid): the stock entry's M0B_TC_G_SPRITE geometry. With an exact
// box (box != nullptr) it names that box instead (ACTUAL), and carries the sprite's transform for the stock
// whole-sprite cover test. A sprite never records a fill: a fill answer is refused (NX_WHY_FILL, before any credit) and
// the cameras' full entry resolves and credits it. An excursion-tracked object keeps the sprite geometry (R7's
// NH_EXC_FIX): its excursion reads it.
static NX_M0B_COLD uint8_t nxResolveSpriteAsk(NxState* nx, M0bTc* t, M0b* m, Renderer* r, int32_t tpag, float x, float y,
                                              float ox, float oy, float xs, float ys, float ang, float alpha,
                                              const float* box, uint32_t allow, bool canCacheObj, uint16_t obj,
                                              uint8_t* outFillMask, float* outAlphaMul, NxFadeSplit* outFade,
                                              uint32_t* outWhy) {
    uint16_t curObj = (canCacheObj && obj < NX_MAX_OBJS) ? obj : nhCurObj(r);
    bool keepSprGeom = (CtrNeonX_mask & NH_EXC_FIX) != 0u && m->excOn && curObj < COMPOSE_MAX_OBJECTS &&
                       m0bTcExcTracked(m, curObj);
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = M0B_TC_G_SPRITE;
    q.g[0] = ox; q.g[1] = oy; q.g[2] = xs; q.g[3] = ys; q.g[4] = ang;
    float sprite[5] = { ox, oy, xs, ys, ang };
    if (box != nullptr && !keepSprGeom) {
        q.p1 = sprite;
        M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, 0.0f, 0.0f, box[0], box[1], box[2], box[3]);
    }
    return nxResolveSlowEx(nx, t, m, r, &q, allow, canCacheObj, obj, outFillMask, outAlphaMul, outFade, outWhy, 0u);
}

// Lookup placeMap[place], also resolving kind==7 (hazard latch) when inst & bounds are available.
NX_M0B_INL uint8_t nhLookupPlaceLatch(NxState* nx, M0bTc* t, const M0b* m, const Instance* inst,
                                      uint8_t place, float bBot, bool hasBox,
                                      float* outAlphaMul, NxFadeSplit* outFade) {
    uint8_t pt = nhLookupPlace(nx, t, place, outAlphaMul, outFade);
    if (__builtin_expect(pt != 0xFDu, 1)) return pt;
    if (place < COMPOSE_MAX_PLACEMENTS && inst != nullptr) {
        const NxPlaceMap* pm = &nx->placeMap[place];
        if (pm->placeGen == nx->placeGen && pm->kind == 7u) {
            if (CtrM0b_landed(inst)) {
                if (pm->mask != 0u) {
                    *outAlphaMul = 1.0f;
                    nxMarkSeen(t, place, 1u);
                    if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; }
                    return pm->mask;
                }
            } else if (hasBox) {
                float landY = pm->minLandRow >= 100000 ? 1.0e9f : m->frame.viewY + (float) (pm->minLandRow - 2) * m->frame.cy;
                if (bBot < landY) {
                    *outAlphaMul = 1.0f;
                    nxMarkSeen(t, place, 1u);
                    if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; }
                    return pm->custN;
                }
            }
        }
    }
    return 0xFDu;
}

// Compute sprite room-space box (exact when ang==0, conservative envelope when ang!=0).
NX_M0B_INL bool nhSpriteBox(const Renderer* r, int32_t tpag, float x, float y, float ox, float oy,
                            float xs, float ys, float ang,
                            float* outL, float* outT, float* outR, float* outB, bool* outExact) {
    if (r->dataWin == nullptr || (uint32_t) tpag >= r->dataWin->tpag.count) return false;
    const TexturePageItem* tp = &r->dataWin->tpag.items[tpag];
    float lx0 = ((float) tp->targetX - ox) * xs;
    float lx1 = lx0 + (float) tp->targetWidth * xs;
    float ly0 = ((float) tp->targetY - oy) * ys;
    float ly1 = ly0 + (float) tp->targetHeight * ys;
    if (__builtin_expect(ang == 0.0f, 1)) {
        *outL = x + (lx0 < lx1 ? lx0 : lx1);
        *outR = x + (lx0 < lx1 ? lx1 : lx0);
        *outT = y + (ly0 < ly1 ? ly0 : ly1);
        *outB = y + (ly0 < ly1 ? ly1 : ly0);
        *outExact = true;
        return true;
    }
    float ax0 = lx0 < 0.0f ? -lx0 : lx0, ax1 = lx1 < 0.0f ? -lx1 : lx1;
    float ay0 = ly0 < 0.0f ? -ly0 : ly0, ay1 = ly1 < 0.0f ? -ly1 : ly1;
    float rmax = (ax0 > ax1 ? ax0 : ax1) + (ay0 > ay1 ? ay0 : ay1);
    *outL = x - rmax; *outR = x + rmax;
    *outT = y - rmax; *outB = y + rmax;
    *outExact = false;
    return true;
}

// Exact separation of takesStay (compose.c:3788) and marginDraw (compose.c:3862):
// - stay only triggers when bounds cover ALL four view edges (never for small bullets!).
// - margin only triggers when bottom <= viewY (not top <= viewY!).
NX_M0B_INL bool nhStayMarginOk(const ComposeFrame* f, bool needStay, bool needMargin,
                               float bL, float bT, float bR, float bB, bool hasBox, bool exactBox) {
    if (!needStay && !needMargin) return true;
    if (!hasBox) return false;
    float py = 2.5f * f->cy;
    if (needStay) {
        float px = 2.5f * f->cx;
        if (!(bL > f->viewX + px || bT > f->viewY + py || bR < f->viewR - px || bB < f->viewB - py)) {
            return false;
        }
    }
    if (needMargin) {
        float testY = exactBox ? bB : bT;
        if (!(testY > f->viewY + py)) return false;
    }
    return true;
}

// Fast 0-piece drop for wholly-above OFF_IMAGE draws (bB + 2.5*cy <= viewY) strictly outside
// every piece of placement `pl` AND outside the scene's margin band (extend == NONE guaranteed by V3).
static NX_M0B_COLD bool nhTryAboveCull(const NxState* nx, const ComposeFrame* f, uint8_t pl,
                                       float bL, float bR, float bB, bool hasX) {
    if (!nx->curState.plainWorld || nx->logicalArmed != 0u ||
        (nx->rbFrame == 0u && (f->observersRuntime != 0 || f->observerCount != 0)) ||
        pl >= f->placementCount || !(f->icx > 0.0f && f->icy > 0.0f)) {
        return false;
    }
    if (pl < COMPOSE_MAX_PLACEMENTS &&
        (nx->placeMap[pl].placeGen != nx->placeGen || nx->placeMap[pl].kind == 7u)) {
        return false;
    }
    if (f->interval == nullptr) return false;
    float py = 2.5f * f->cy;
    if (!(bB + py <= f->viewY)) return false;
    float px = 2.5f * f->cx;
    float sx0 = hasX ? (bL - px - f->viewX) * f->icx : -1.0e30f;
    float sx1 = hasX ? (bR + px - f->viewX) * f->icx :  1.0e30f;
    float sy1 = (bB + py - f->viewY) * f->icy;
    const ComposePlacement* cp = &f->placements[pl];
    for (uint32_t i = 0; i < cp->count; i++) {
        const ComposePiece* p = &f->pieces[cp->first + i];
        if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
        if (p->op != COMPOSE_OP_TRANSLATE ||
            (p->flags & (COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_GATED)) != 0) {
            return false;
        }
        if (sy1 + p->dy > (float) p->clipRect.y0 &&
            (!hasX || (sx1 + p->dx > (float) p->clipRect.x0 && sx0 + p->dx < (float) p->clipRect.x1))) {
            return false;
        }
    }
    uint32_t mPlace = Compose_marginBandPlace(f);
    if (mPlace < f->placementCount) {
        const ComposePlacement* mp = &f->placements[mPlace];
        for (uint32_t i = 0; i < mp->count; i++) {
            const ComposePiece* p = &f->pieces[mp->first + i];
            if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
            if (p->op != COMPOSE_OP_TRANSLATE) return false;
            if (sy1 + p->dy > (float) p->clipRect.y0 &&
                (!hasX || (sx1 + p->dx > (float) p->clipRect.x0 && sx0 + p->dx < (float) p->clipRect.x1))) {
                return false;
            }
        }
    }
    return true;
}

#define NX_NOBOX_KIND(call) ((call) == COMPOSE_CALL_TEXT ? COMPOSE_BOUNDS_FIRST_CORNER : COMPOSE_BOUNDS_UNKNOWN)
// Out-of-line chained else:next resolver (keeps nhEvalV3Rule small in .text.hot.neonx!). A call with no box (!hasBox)
// gives the composer a text's first corner (COMPOSE_CALL_TEXT, its stock kind) or unknown bounds (every other call):
// a row that knows that kind compares them, so it is asked.
static NX_M0B_COLD uint8_t nhEvalV3Next(NxState* nx, M0bTc* t, const M0b* m, const Instance* inst,
                                        uint8_t call, uint8_t rf, const NxV3Rule* v3,
                                        float bL, float bT, float bR, float bB, bool hasBox, bool exactBox,
                                        float* outAlphaMul, NxFadeSplit* outFade) {
    if (v3->nextKind == 0u || v3->nextResId > COMPOSE_MAX_RESOLVERS) return 0xFDu;
    const ComposeFrame* f = &m->frame;
    uint8_t nf = v3->nextFlags;
    uint8_t nknown = (uint8_t) ((nf >> 1) & 0x0Fu);
    uint8_t pl = 0xFFu;
    if (v3->nextKind == COMPOSE_SPEC_RULE_INSTANCE_ROW) {
        if (inst == nullptr) return 0xFDu;
        pl = ((float) inst->y >= f->line[v3->nextResId][0]) ? v3->nextPlace[0] : v3->nextPlace[1];
    } else if (v3->nextKind == COMPOSE_SPEC_RULE_CALL_BOUNDS) {
        if (!nx->curState.plainWorld) return 0xFDu;
        if (!hasBox) {
            if ((nknown & (1u << NX_NOBOX_KIND(call))) != 0u) return 0xFDu;
            pl = v3->nextPlace[2];
        } else if ((nknown & (1u << COMPOSE_BOUNDS_ACTUAL)) == 0u || bL > bR) {
            pl = v3->nextPlace[2];
        } else {
            float nl0 = f->line[v3->nextResId][0];
            if (bT >= nl0) {
                pl = v3->nextPlace[0];
            } else if ((nf & 1u) != 0u) {
                float nl1 = f->line[v3->nextResId][1];
                if (exactBox) pl = (bB > nl1) ? v3->nextPlace[3] : v3->nextPlace[1];
                else if (bB <= nl1) pl = v3->nextPlace[1];
                else return 0xFDu;
            } else {
                if (exactBox || bB < nl0) pl = v3->nextPlace[1];
                else return 0xFDu;
            }
        }
    } else {
        return 0xFDu;
    }
    if (pl == 0xFFu) return 0xFDu;
    if (!nhStayMarginOk(f, (nf & 0x20u) != 0u, (rf & 2u) != 0u, bL, bT, bR, bB, hasBox, exactBox)) {
        if (hasBox && exactBox && (CtrNeonX_mask & NH_RULE_V3B) != 0u &&
            nhTryAboveCull(nx, f, pl, bL, bR, bB, true)) {
            nxMarkSeen(t, pl, 1u);
            if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
            return 0xFFu;
        }
        return 0xFDu;
    }
    return nhLookupPlaceLatch(nx, t, m, inst, pl, bB, hasBox, outAlphaMul, outFade);
}

// Evaluate NH_RULE_V3 direct resolver row (reads frame->line[resId][0..1] live, zero lineHash!).
static NX_M0B_CODE uint8_t nhEvalV3Rule(NxState* nx, M0bTc* t, const M0b* m, const Instance* inst,
                                        uint8_t call, uint8_t p0, uint8_t p1, uint8_t rf, const NxV3Rule* v3,
                                        float bL, float bT, float bR, float bB, bool hasBox, bool exactBox,
                                        float* outAlphaMul, NxFadeSplit* outFade) {
    const ComposeFrame* f = &m->frame;
    if (__builtin_expect(v3->resId > COMPOSE_MAX_RESOLVERS, 0)) return 0xFDu;
    uint32_t br = 0u;
    uint8_t pl = p0;
    if (v3->subKind == COMPOSE_SPEC_RULE_INSTANCE_ROW) {
        if (inst == nullptr) return 0xFDu;
        br = ((float) inst->y >= f->line[v3->resId][0]) ? 0u : 1u;
        pl = br == 0u ? p0 : p1;
    } else if (v3->subKind == COMPOSE_SPEC_RULE_CALL_BOUNDS) {
        if (!nx->curState.plainWorld) return 0xFDu;
        if (!hasBox) {
            if ((v3->known & (1u << NX_NOBOX_KIND(call))) != 0u) return 0xFDu;
            br = 2u; pl = v3->place2;
        } else if ((v3->known & (1u << COMPOSE_BOUNDS_ACTUAL)) == 0u || bL > bR) {
            br = 2u; pl = v3->place2;
        } else {
            float l0 = f->line[v3->resId][0];
            if (bT >= l0) {
                br = 0u; pl = p0;
            } else if ((rf & 4u) != 0u) {
                float l1 = f->line[v3->resId][1];
                if (exactBox) {
                    if (bB > l1) { br = 3u; pl = v3->place3; }
                    else { br = 1u; pl = p1; }
                } else if (bB <= l1) {
                    br = 1u; pl = p1;
                } else {
                    return 0xFDu;
                }
            } else {
                if (exactBox || bB < l0) { br = 1u; pl = p1; }
                else return 0xFDu;
            }
        }
    } else if (v3->subKind == COMPOSE_SPEC_RULE_COVER) {
        if (!nx->curState.plainWorld) return 0xFDu;
        float slack = f->line[v3->resId][0];
        bool can = (call != COMPOSE_CALL_PRIMITIVE && call != COMPOSE_CALL_TEXT);
        bool covers = can && hasBox && !(bL > bR) && (v3->known & (1u << COMPOSE_BOUNDS_ACTUAL)) != 0u &&
                      f->viewX + slack >= bL && f->viewY + slack >= bT &&
                      bR + slack >= f->viewR && bB + slack >= f->viewB;
        if (covers) {
            if (v3->coverFill != 0u || !exactBox) return 0xFDu;
            br = 0u; pl = p0;
        } else {
            br = 1u; pl = p1;
        }
    } else {
        return 0xFDu;
    }
    if (__builtin_expect(pl == 0xFFu, 0)) {
        return nhEvalV3Next(nx, t, m, inst, call, rf, v3, bL, bT, bR, bB, hasBox, exactBox, outAlphaMul, outFade);
    }
    if (!nhStayMarginOk(f, ((v3->stayMask >> br) & 1u) != 0u, (rf & 2u) != 0u,
                        bL, bT, bR, bB, hasBox, exactBox)) {
        if (hasBox && (call == COMPOSE_CALL_SPRITE || call == COMPOSE_CALL_RECT) &&
            (CtrNeonX_mask & NH_RULE_V3B) != 0u &&
            nhTryAboveCull(nx, f, pl, bL, bR, bB, true)) {
            nxMarkSeen(t, pl, 1u);
            if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
            return 0xFFu;
        }
        return 0xFDu;
    }
    return nhLookupPlaceLatch(nx, t, m, inst, pl, bB, hasBox, outAlphaMul, outFade);
}

// Learn a persistent V3 rule directly via Compose_specRuleEx (avoids TwoCam_askDraw on 1st draw too!).
static NX_M0B_COLD uint8_t nhTryLearnV3RuleEv(NxState* nx, M0bTc* t, M0b* m, const Instance* inst,
                                              uint16_t obj, uint8_t ev, uint8_t call, int32_t tpag,
                                              float bL, float bT, float bR, float bB, bool hasBox, bool exactBox,
                                              float* outAlphaMul, NxFadeSplit* outFade, uint32_t* outWhy) {
    if ((CtrNeonX_mask & (NH_RULE_V3 | NX_OBJ_PERSIST)) != (NH_RULE_V3 | NX_OBJ_PERSIST)) return 0xFDu;
    if (m->battle.group == 20 || m->frame.route != COMPOSE_ROUTE_COMPOSED ||
        (m->frame.observersRuntime != 0 && nx->rbFrame == 0u)) return 0xFDu;
    bool unsited = (obj == COMPOSE_NO_OBJECT);
    if (!unsited && (obj >= NX_MAX_OBJS || m0bTcExcTracked(m, obj))) return 0xFDu;
    ComposeSite site;
    site.object = obj;
    site.event = ev;
    site.call = call;
    site.asset = (int16_t) m0bSpriteOf(m, tpag);
    t->lastSite = site;
    ComposeSpecRuleEx ex;
    if (!Compose_specRuleEx(&m->frame, &site, &ex)) return 0xFDu;
    if ((ex.coverFill & 2u) != 0u && (CtrNeonX_mask & NH_RULE_V3B) == 0u) return 0xFDu;

    bool toObj = (!unsited && ev == COMPOSE_EVENT_DRAW && call == COMPOSE_CALL_SPRITE && ex.callWide != 0u);
    uint32_t sk = Compose_siteKey(&site);
    uint32_t slot = (obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u);
    if (ex.kind == COMPOSE_SPEC_RULE_FIXED || ex.kind == COMPOSE_SPEC_RULE_NATIVE_STRIKE) {
        const bool strike = ex.kind == COMPOSE_SPEC_RULE_NATIVE_STRIKE;
        uint8_t rf = (uint8_t) ((ex.stay != 0u ? 1u : 0u) | (ex.offers != 0u ? 2u : 0u));
        if (toObj && !strike) {
            NxObjRule* r = &nx->objRule[obj];
            r->kind = NX_OR_PLACE; r->place0 = ex.place[0]; r->flags = rf | 8u;
            nx->objGen[obj] = nx->topoGen;
        } else {
            NxSiteRule* sr = &nx->siteRule[slot];
            sr->gen = nx->topoGen; sr->key = sk; sr->obj = obj;
            sr->kind = strike ? NX_OR_NATIVE_STRIKE : NX_OR_PLACE; sr->place0 = ex.place[0]; sr->flags = rf;
        }
        if (!nhStayMarginOk(&m->frame, (rf & 1u) != 0u, (rf & 2u) != 0u,
                            bL, bT, bR, bB, hasBox, exactBox)) {
            if (hasBox && (call == COMPOSE_CALL_SPRITE || call == COMPOSE_CALL_RECT) &&
                (CtrNeonX_mask & NH_RULE_V3B) != 0u &&
                nhTryAboveCull(nx, &m->frame, ex.place[0], bL, bR, bB, true)) {
                nxMarkSeen(t, ex.place[0], 1u);
                if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                return 0xFFu;
            }
            return 0xFDu;
        }
        if (strike) {
            *outWhy = ex.place[0]; // transient place payload, not a stock refusal
            return NX_TAG_NATIVE_STRIKE;
        }
        return nhLookupPlaceLatch(nx, t, m, inst, ex.place[0], bB, hasBox, outAlphaMul, outFade);
    }
    uint8_t rf = (uint8_t) ((ex.offers != 0u ? 2u : 0u) | (ex.straddle != 0u ? 4u : 0u));
    NxV3Rule v3;
    memset(&v3, 0, sizeof(v3));
    v3.resId = ex.resId;
    v3.subKind = ex.kind;
    v3.known = ex.known;
    v3.place2 = ex.place[2];
    v3.place3 = ex.place[3];
    v3.stayMask = ex.stay;
    v3.coverFill = (uint8_t) (ex.coverFill & 1u);
    v3.nextResId = ex.nextResId;
    v3.nextKind = ex.nextKind;
    v3.nextFlags = ex.nextFlags;
    memcpy(v3.nextPlace, ex.nextPlace, 4u);
    if (toObj) {
        NxObjRule* r = &nx->objRule[obj];
        r->kind = NX_OR_RES_ROW; r->place0 = ex.place[0]; r->place1 = ex.place[1];
        r->flags = rf | 8u; r->v3 = v3;
        nx->objGen[obj] = nx->topoGen;
    } else {
        NxSiteRule* sr = &nx->siteRule[slot];
        sr->gen = nx->topoGen; sr->key = sk; sr->obj = obj;
        sr->kind = NX_OR_RES_ROW; sr->place0 = ex.place[0]; sr->place1 = ex.place[1];
        sr->flags = rf; sr->v3 = v3;
    }
    return nhEvalV3Rule(nx, t, m, inst, call, ex.place[0], ex.place[1], rf, &v3,
                        bL, bT, bR, bB, hasBox, exactBox, outAlphaMul, outFade);
}

NX_M0B_INL uint8_t nhTryLearnV3Rule(NxState* nx, M0bTc* t, M0b* m, const Instance* inst,
                                    uint16_t obj, uint8_t call, int32_t tpag,
                                    float bL, float bT, float bR, float bB, bool hasBox, bool exactBox,
                                    float* outAlphaMul, NxFadeSplit* outFade, uint32_t* outWhy) {
    return nhTryLearnV3RuleEv(nx, t, m, inst, obj, COMPOSE_EVENT_DRAW, call, tpag,
                             bL, bT, bR, bB, hasBox, exactBox, outAlphaMul, outFade, outWhy);
}

// The group run for a draw its lookup asked for (0xFB): its one admission (nhBeginOrExtendGroup), which credits it, or
// 0: refused before any credit, the cameras' draw.
static NX_M0B_COLD uint32_t nhPrepGroup(NxState* nx, M0b* m, NxFadeSplit* fs,
                                        float bL, float bT, float bR, float bB, bool hasBox,
                                        uint32_t needAux, uint32_t needText) {
    return nhBeginOrExtendGroup(nx, m, fs->grpMask, fs->grpClip, bL, bT, bR, bB, hasBox, 1u + fs->count, needAux, needText,
                                fs);
}

// A non-sprite query's bounds as the composer gets them (m0bTcBounds over the stock entry's place: its operands'
// bounds and kind), worked out once a draw and only by the paths that read them (a part's are its ink, m0bPartBox).
typedef struct {
    float b[4];
    uint8_t kind, done;
} NxQBox;
NX_M0B_INL void nhQBounds(const M0bTcDraw* q, NxQBox* qb) {
    if (qb->done) return;
    bool plain;
    // As in m0bTcOperands: m0bTcBounds leaves a missing box untouched.
    memset(qb->b, 0, sizeof(qb->b));
    qb->kind = (uint8_t) m0bTcBounds(q, qb->b, &plain);
    qb->done = 1;
}

// Placement for the entries other than the sprite (RECT, TEXT, LINE, TRIANGLE, SPRITE_PART, TRIFAN, LINES), asked with
// the stock camera entry's own query q (its call, kind, geometry, bounds kind, reach and alpha), so the
// ask and every cached rule read the operands the cameras' entry gives the composer. A rule reads q's bounds (qb) as
// the composer does: ACTUAL bounds are exact, any other kind is no box (NX_NOBOX_KIND). A full-panel fill
// (NX_ALLOW_FILL) returns its panel bits in *outFill with tag 0xFF. 0xFE: *outWhy, nothing credited.
static NX_M0B_COLD uint8_t nxStrikeRect(NxState* nx, M0bTc* t, M0b* m, M0bTcDraw* q, const Instance* owner,
                                       uint8_t place, uint32_t allow, float* am, NxFadeSplit* fade);

static NX_M0B_COLD uint8_t nhResolveOther(NxState* nx, M0bTc* t, M0b* m, Renderer* r, M0bTcDraw* q, NxQBox* qb,
                                          uint32_t allow, bool allowCache, float* outAlphaMul, NxFadeSplit* outFade,
                                          uint8_t* outFill, uint32_t* outWhy, uint32_t callBucket) {
    *outAlphaMul = 1.0f;
    *outFill = 0u;
    *outWhy = NX_WHY_ROUTE;
    if (outFade != nullptr) { outFade->count = 0; outFade->grpMask = 0; }
    if (t->pair.drawHookOn == 0) {
        // (NX_ALLOW_GLYPHS: m0bTcLean's ONCE under the frame's cameras, their puts the stock set's; no placement)
        if ((allow & NX_ALLOW_GLYPHS) != 0u) {
            if (nx->allMask != t->mask || nx->grpOpen || !nhGlyphPuts(nx, t, r, q, nx->allMask)) {
                *outWhy = NX_WHY_HOOK;
                return 0xFEu;
            }
            nx->glyphPlace = 0xFFu;
        }
        return nx->allMask;
    }
    // A text call's glyphs take the composer's own answer, never a kept rule's (read and credited at once).
    if (__builtin_expect((allow & NX_ALLOW_GLYPHS) != 0u, 0))
        return nxResolveSlowEx(nx, t, m, r, q, allow, false, 0, outFill, outAlphaMul, outFade, outWhy, callBucket);

    const uint8_t call = q->call;
    const int32_t tpag = q->tpag;
    uint16_t obj = 0;
    bool sited = false;
    uint32_t fmMask = CtrNeonX_mask;
    if (allowCache && (fmMask & NX_OBJ_PERSIST) != 0 && (fmMask & (NH_RULE_V2 | NH_RULE_V3)) != 0) {
        const Runner* runner = r->runner;
        const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
        const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
        sited = (inst != nullptr && vm->currentEventType == EVENT_DRAW &&
                 vm->currentEventSubtype != 64 && vm->currentEventSubtype != 74 && vm->currentEventSubtype != 75 &&
                 m0bTcFastObj(m, vm, inst, &obj) && obj < NX_MAX_OBJS);
        const NxSiteRule* sr = nullptr;
        bool tables = false; // (the site table applies: a sited draw, or an unsited overworld part)
        uint8_t uev = COMPOSE_EVENT_DRAW;
        if (sited) {
            tables = true;
            uint32_t sk = m0bTcFastKey(m, COMPOSE_EVENT_DRAW, call, tpag);
            sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
            if (!(sr->gen == nx->topoGen && sr->obj == obj && sr->key == sk)) sr = nullptr;
        } else if (inst == nullptr && vm != nullptr && call == COMPOSE_CALL_SPRITE &&
                   m0bLingerNow == nullptr && m0bRetainNow == nullptr && (fmMask & NH_RULE_V3) != 0 &&
                   m->battle.group != 20 && m->frame.route == COMPOSE_ROUTE_COMPOSED &&
                   (m->frame.observersRuntime == 0 || nx->rbFrame != 0u)) {
            // Cache unsited overworld room-tile SPRITE_PART rules (kills 213 misses/f in room 57, 125 in r134, 123 in r194!).
            tables = true;
            int32_t sub = vm->currentEventSubtype;
            uev = (uint8_t) (vm->currentEventType != EVENT_DRAW ? COMPOSE_EVENT_OTHER
                             : (sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW));
            uint32_t sk = m0bTcFastKey(m, uev, call, tpag);
            sr = &nx->siteRule[((uint32_t) COMPOSE_NO_OBJECT ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
            if (!(sr->gen == nx->topoGen && sr->obj == (uint16_t) COMPOSE_NO_OBJECT && sr->key == sk)) sr = nullptr;
        }
        // A writer's text asks its CALL_BOUNDS row with its first corner (a point: FIRST_CORNER bounds, [2..3] repeating
        // [0..1]), which nhEvalV3Rule takes for no box and sends to the composer. The row answers it as chainPlace does:
        // unknown bounds its else (place 2), then the corner's y against the row's lines. A point covers no view, so a
        // placement's stay is never taken (takesStay), and marginDraw reads ACTUAL bounds alone; the point is never
        // used as a box for a latch, a stay or a cull. A placement that waits on a landing keeps the composer's ask.
        if (call == COMPOSE_CALL_TEXT && sited && sr != nullptr && sr->kind == NX_OR_RES_ROW &&
            sr->v3.subKind == COMPOSE_SPEC_RULE_CALL_BOUNDS && sr->v3.resId <= COMPOSE_MAX_RESOLVERS &&
            nx->curState.plainWorld && !nx->logicalArmed && !m->excOn) {
            nhQBounds(q, qb);
            if (qb->kind == COMPOSE_BOUNDS_FIRST_CORNER && qb->b[0] == qb->b[2] && qb->b[1] == qb->b[3]) {
                const float* ln = m->frame.line[sr->v3.resId];
                uint8_t pl = sr->v3.place2;
                if ((sr->v3.known & (1u << COMPOSE_BOUNDS_FIRST_CORNER)) != 0u)
                    pl = qb->b[1] >= ln[0] ? sr->place0 : (sr->flags & 4u) != 0u && qb->b[3] > ln[1] ? sr->v3.place3 : sr->place1;
                if (pl < m->frame.placementCount && pl < COMPOSE_MAX_PLACEMENTS && m->frame.viewX < m->frame.viewR &&
                    !nxPlaceWaits(&m->frame, pl)) {
                    uint8_t pt = nhLookupPlace(nx, t, pl, outAlphaMul, outFade);
                    if (pt != 0xFDu) {
                        NX_TEXT_COUNT(corners);
                        return pt;
                    }
                }
            }
        }
        if (sr != nullptr && sr->kind == NX_OR_NATIVE_STRIKE) {
            nhQBounds(q, qb);
            const bool exact = qb->kind == COMPOSE_BOUNDS_ACTUAL;
            if (nhStayMarginOk(&m->frame, (sr->flags & 1u) != 0u, (sr->flags & 2u) != 0u,
                               qb->b[0], qb->b[1], qb->b[2], qb->b[3], exact, exact)) {
                const uint8_t tag = nxStrikeRect(nx, t, m, q, inst, sr->place0, allow, outAlphaMul, outFade);
                if (tag != 0xFDu) return tag;
            } else if (exact && (fmMask & NH_RULE_V3B) != 0u &&
                       nhTryAboveCull(nx, &m->frame, sr->place0, qb->b[0], qb->b[2], qb->b[3], true)) {
                nxMarkSeen(t, sr->place0, 1u);
                if ((fmMask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                return 0xffu;
            }
        }
        if (sr != nullptr && sr->kind == NX_OR_PLACE && (sr->flags & 3u) == 0u) {
            // A placement's own rule with no stay or margin guard reads no bounds (a latch's place, below, does).
            uint8_t pt = nhLookupPlace(nx, t, sr->place0, outAlphaMul, outFade);
            if (__builtin_expect(pt != 0xFDu, 1)) return pt;
        }
        if (sr != nullptr ? (sr->kind == NX_OR_PLACE || sr->kind == NX_OR_RES_ROW)
                          : (tables && (fmMask & NH_RULE_V3) != 0)) {
            nhQBounds(q, qb);
            const bool box = qb->kind == COMPOSE_BOUNDS_ACTUAL;
            const float bL = qb->b[0], bT = qb->b[1], bR = qb->b[2], bB = qb->b[3];
            uint8_t pt = 0xFDu;
            if (sr == nullptr) {
                pt = sited ? nhTryLearnV3Rule(nx, t, m, inst, obj, call, tpag, bL, bT, bR, bB, box, box, outAlphaMul, outFade, outWhy)
                           : nhTryLearnV3RuleEv(nx, t, m, nullptr, (uint16_t) COMPOSE_NO_OBJECT, uev, call, tpag,
                                                bL, bT, bR, bB, box, box, outAlphaMul, outFade, outWhy);
                if (pt == NX_TAG_NATIVE_STRIKE) {
                    const uint8_t place = (uint8_t) *outWhy;
                    *outWhy = NX_WHY_ROUTE;
                    pt = nxStrikeRect(nx, t, m, q, inst, place, allow, outAlphaMul, outFade);
                }
            } else if (sr->kind == NX_OR_RES_ROW) {
                pt = nhEvalV3Rule(nx, t, m, sited ? inst : nullptr, call, sr->place0, sr->place1, sr->flags, &sr->v3,
                                  bL, bT, bR, bB, box, box, outAlphaMul, outFade);
            } else if (nhStayMarginOk(&m->frame, (sr->flags & 1u) != 0u, (sr->flags & 2u) != 0u, bL, bT, bR, bB, box, box)) {
                pt = sited ? nhLookupPlaceLatch(nx, t, m, inst, sr->place0, bB, box, outAlphaMul, outFade)
                           : nhLookupPlace(nx, t, sr->place0, outAlphaMul, outFade);
            } else if (box && (call == COMPOSE_CALL_SPRITE || call == COMPOSE_CALL_RECT) &&
                       (fmMask & NH_RULE_V3B) != 0u && nhTryAboveCull(nx, &m->frame, sr->place0, bL, bR, bB, true)) {
                nxMarkSeen(t, sr->place0, 1u);
                if ((fmMask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                pt = 0xFFu;
            }
            if (__builtin_expect(pt != 0xFDu, 1)) return pt;
        }
    }
    uint8_t fm = 0u;
    uint8_t tag = nxResolveSlowEx(nx, t, m, r, q, allow & (NX_ALLOW_FILL | NX_ALLOW_FADE | NX_ADMIT_PLAIN_ONLY), sited, obj,
                                  &fm, outAlphaMul, outFade, outWhy, callBucket);
    *outFill = tag == 0xFEu ? 0u : fm;
    return tag;
}

NX_M0B_INL bool nxSpriteYRange(const Renderer* r, int32_t tpag, float y, float ox, float oy,
                               float xs, float ys, float ang, float* outMinY, float* outMaxY) {
    if (r->dataWin == nullptr || (uint32_t) tpag >= r->dataWin->tpag.count) return false;
    const TexturePageItem* tp = &r->dataWin->tpag.items[tpag];
    float ly0 = ((float) tp->targetY - oy) * ys;
    float ly1 = ly0 + (float) tp->targetHeight * ys;
    if (ang == 0.0f) {
        *outMinY = y + (ly0 < ly1 ? ly0 : ly1);
        *outMaxY = y + (ly0 < ly1 ? ly1 : ly0);
        return true;
    }
    float lx0 = ((float) tp->targetX - ox) * xs;
    float lx1 = lx0 + (float) tp->targetWidth * xs;
    float ax0 = lx0 < 0.0f ? -lx0 : lx0, ax1 = lx1 < 0.0f ? -lx1 : lx1;
    float ay0 = ly0 < 0.0f ? -ly0 : ly0, ay1 = ly1 < 0.0f ? -ly1 : ly1;
    float rmax = (ax0 > ax1 ? ax0 : ax1) + (ay0 > ay1 ? ay0 : ay1);
    *outMinY = y - rmax;
    *outMaxY = y + rmax;
    return true;
}

// Unified secondary rule evaluator for BOTH objRule and siteRule (cuts ~5 KB duplication in half!).
// 0xFE: a repeat_once placement's kept refusal (nxResolveSlowEx), before any credit.
static NX_M0B_COLD uint8_t nhEvalRule(NxState* nx, M0bTc* t, M0b* m, Renderer* r,
                                      const Instance* inst, uint8_t k, uint8_t m0, uint8_t m1,
                                      uint8_t rf, uint8_t p0, uint8_t p1, uint8_t custSlot, uint8_t mmask,
                                      int32_t minLandRow, uint32_t auxGen, float l0, float l1,
                                      int32_t tpag, float y, float ox, float oy, float xs, float ys, float ang,
                                      float* outAlphaMul, NxFadeSplit* outFade) {
    if (k == NX_OR_PLACE) {
        float bL = 0.0f, bT = 0.0f, bR = 0.0f, bB = 0.0f;
        bool hasY = false;
        if ((rf & 3u) != 0u) {
            hasY = nxSpriteYRange(r, tpag, y, ox, oy, xs, ys, ang, &bT, &bB);
            if (!hasY) return 0xFDu;
            float py = 2.5f * m->frame.cy;
            bool stayOk = (rf & 1u) == 0u || (bT > m->frame.viewY + py || bB < m->frame.viewB - py);
            bool margOk = (rf & 2u) == 0u || ((ang == 0.0f ? bB : bT) > m->frame.viewY + py);
            if (!stayOk || !margOk) {
                if ((CtrNeonX_mask & NH_RULE_V3B) != 0u &&
                    nhTryAboveCull(nx, &m->frame, p0, 0.0f, 0.0f, bB, false)) {
                    nxMarkSeen(t, p0, 1u);
                    if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                    return 0xFFu;
                }
                return 0xFDu;
            }
        } else if (p0 < COMPOSE_MAX_PLACEMENTS && nx->placeMap[p0].kind == 7u) {
            hasY = nxSpriteYRange(r, tpag, y, ox, oy, xs, ys, ang, &bT, &bB);
        }
        (void) bL; (void) bR;
        return nhLookupPlaceLatch(nx, t, m, inst, p0, bB, hasY, outAlphaMul, outFade);
    }
    if (k == NX_OR_FIXED) {
        nxMarkSeen(t, p0, 1u);
        if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
        return m0;
    }
    if (k == NX_OR_FIXED_SAFE_SM) {
        float mn, mx;
        if (nxSpriteYRange(r, tpag, y, ox, oy, xs, ys, ang, &mn, &mx) &&
            mn > m->frame.viewY + 2.5f * m->frame.cy) {
            nxMarkSeen(t, p0, 1u);
            if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
            return m0;
        }
        return 0xFDu;
    }
    if (k == NX_OR_INST_Y && inst != nullptr && auxGen == nx->lineGen) {
        uint32_t br = ((float) inst->y >= l0) ? 0u : 1u;
        float mn, mx;
        if ((mmask >> br & 1u) == 0 ||
            (nxSpriteYRange(r, tpag, y, ox, oy, xs, ys, ang, &mn, &mx) &&
             mn > m->frame.viewY + 2.5f * m->frame.cy)) {
            nxMarkSeen(t, br == 0u ? p0 : p1, 1u);
            if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
            return br == 0u ? m0 : m1;
        }
        return 0xFDu;
    }
    if ((k == NX_OR_CUSTOM_FIXED || k == NX_OR_CUSTOM_SAFE_SM) &&
        auxGen == nx->custGen && custSlot < nx->ruleCustN) {
        if (k == NX_OR_CUSTOM_SAFE_SM) {
            float mn, mx;
            if (!nxSpriteYRange(r, tpag, y, ox, oy, xs, ys, ang, &mn, &mx) ||
                mn <= m->frame.viewY + 2.5f * m->frame.cy) return 0xFDu;
        }
        const NxRuleCust* rc = &nx->ruleCust[custSlot];
        uint8_t ctag = nxAddCustomSet(nx, rc->cam, rc->count);
        if (ctag != 0) {
            nxMarkSeen(t, p0, 1u);
            if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.customCmds++; }
            return ctag;
        }
        return 0xFDu;
    }
    if (k == NX_OR_REPEAT_ONCE) return 0xFEu;
    if (k == NX_OR_LATCH && auxGen == nx->custGen && inst != nullptr) {
        if (CtrM0b_landed(inst)) {
            if (m0 != 0) {
                nxMarkSeen(t, p0, 1u);
                if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                return m0;
            }
        } else {
            float mn, mx;
            float landY = minLandRow >= 100000 ? 1.0e9f : m->frame.viewY + (float) (minLandRow - 2) * m->frame.cy;
            if (nxSpriteYRange(r, tpag, y, ox, oy, xs, ys, ang, &mn, &mx) && mx < landY) {
                nxMarkSeen(t, p0, 1u);
                if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                return m1;
            }
        }
        return 0xFDu;
    }
    if (k == NX_OR_BOUNDS_Y && auxGen == nx->lineGen) {
        float mn, mx;
        if (nxSpriteYRange(r, tpag, y, ox, oy, xs, ys, ang, &mn, &mx)) {
            float pad = 2.5f * m->frame.cy;
            if (mn >= l0 + pad && ((mmask & 1u) == 0 || mn > m->frame.viewY + pad)) {
                nxMarkSeen(t, p0, 1u);
                if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                return m0;
            }
            if (mx <= l1 - pad && ((mmask & 2u) == 0 || mn > m->frame.viewY + pad)) {
                nxMarkSeen(t, p1, 1u);
                if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                return m1;
            }
        }
    }
    return 0xFDu;
}

#ifndef CTRPORT_DRAWCHECK
// Exact deferred equivalent of m0bTcLeanExc (ctr_m0b_twocam.inc:1909) for tracked EXCURSION sprite draws
// (e.g. Knight Knight G60/G68 sun shots: 15,356 + 9,885 draws!). Returns base camera mask or 0xFD to ask full.
static NX_M0B_COLD uint8_t nhTryFastExcSprite(NxState* nx, M0bTc* t, M0b* m, Renderer* r,
                                              const Instance* inst, uint16_t obj, int32_t tpag,
                                              float x, float y, float ox, float oy,
                                              float xs, float ys, float ang, float alpha) {
    uint32_t oc = m0bTcObjCall(obj, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE);
    const M0bTcRuleCache* re = &t->ruleCache[(oc ^ (oc >> 8) ^ (oc >> 16)) & (M0B_TC_RULE_SLOTS - 1u)];
    if (re->gen != t->cacheGen || re->objCall != oc || re->kind != TWOCAM_RULE_EXCURSION ||
        (re->callWide == 0 && re->key != m0bTcFastKey(m, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, tpag))) {
        return 0xFDu;
    }
    const Runner* runner = r->runner;
    const DataWin* dw = r->dataWin;
    const ComposeFrame* f = &m->frame;
    if (!m->composed || m0bMode != M0B_PLACED || m0bLingerNow != nullptr || m0bhHold.heldPass != 0 ||
        runner == nullptr || runner->viewCurrent != 0 || inst == nullptr || inst->objectIndex < 0 ||
        COMPOSE_MAX_OBJECTS <= inst->objectIndex || &CtrM0b_excursionNote != nullptr ||
        !(f->cx > 0.0f && f->cy > 0.0f) || dw == nullptr || dw != runner->dataWin ||
        !nx->curState.plainWorld || m0bFastOdd(ang) || m0bFastOdd(x) || m0bFastOdd(y) ||
        m0bFastOdd(ox) || m0bFastOdd(oy) || m0bFastOdd(xs) || m0bFastOdd(ys) ||
        !m0bFastFar(m, x, y, ox, oy, xs, ys, ang)) {
        return 0xFDu;
    }
    const float g[5] = { ox, oy, xs, ys, ang };
    uint32_t kind = Compose_motionKind(m->admission.interval, obj);
    int32_t asset = m0bTcSpriteFast(m, tpag);
    float box[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    M0bExc* e;
    uint8_t active = 0;
    if ((kind != COMPOSE_MOTION_INSTANCE && kind != COMPOSE_MOTION_SPRITE && kind != COMPOSE_MOTION_SKULL) ||
        asset < 0 || asset != inst->spriteIndex || !m->excTurnKnown || (uint32_t) tpag >= dw->tpag.count ||
        m0bTcExcTop(box, r, &dw->tpag.items[tpag], x, y, g[0], g[1], g[2], g[3], g[4], m->excGrid) != COMPOSE_BOUNDS_ACTUAL ||
        (e = m0bExcFind(m, inst, kind, false)) == nullptr || e->self != 0 || !e->rec.sampled ||
        e->rec.step != m->excStep || !(e->top == box[1]) ||
        m0bTcExcRead(&e->rec, e->lifetime, m->excStep, &active) != COMPOSE_MOTION_SAMPLED) {
        return 0xFDu;
    }
    uint32_t br = active != 0 ? 1u : 0u;
    uint8_t mask = re->mask[br], place = re->place[br];
    if (mask == 0 || (mask & nx->allMask) != mask) return 0xFDu;
    if ((re->wait >> br & 1u) != 0 && !CtrM0b_landed(inst)) return 0xFDu;
    bool observe = false;
    bool quickDone = false;
    if (box[0] <= box[2] && box[1] <= box[3] && f->icx > 0.0f && f->icy > 0.0f &&
        fabsf(xs) <= 2.5f && fabsf(ys) <= 2.5f) {
        float px = 4.0f * f->cx, py = 4.0f * f->cy;
        float oL = box[0] - px, oT = box[1] - py, oR = box[2] + px, oB = box[3] + py;
        bool stayOk = ((re->stay >> br) & 1u) == 0u ||
                      (oL > f->viewX || oT > f->viewY || f->viewR > oR || f->viewB > oB);
        bool margOk = ((re->marginMask >> br) & 1u) == 0u ||
                      (((ang == 0.0f ? box[3] : box[1]) - py) > f->viewY);
        if (stayOk && margOk) {
            float pcL = (oL - f->viewX) * f->icx, pcR = (oR - f->viewX) * f->icx;
            float pcT = (oT - f->viewY) * f->icy, pcB = (oB - f->viewY) * f->icy;
            bool anyBot = false, strictIn = false;
            bool canIn = (ang == 0.0f && m0bAlphaByte(alpha) != 0u &&
                          (box[2] - box[0]) > 2.0f * px && (box[3] - box[1]) > 2.0f * py);
            float iL = 0.0f, iT = 0.0f, iR = 0.0f, iB = 0.0f;
            if (canIn) {
                iL = (box[0] + px - f->viewX) * f->icx; iR = (box[2] - px - f->viewX) * f->icx;
                iT = (box[1] + py - f->viewY) * f->icy; iB = (box[3] - py - f->viewY) * f->icy;
            }
            for (uint32_t i = 0; t->pair.count > i; i++) {
                const TwoCamCamera* c = &t->pair.cam[i];
                if ((mask >> i & 1u) == 0 || !c->on || c->panel != TWOCAM_PANEL_BOTTOM) continue;
                float dx = (float) c->dx, dy = (float) c->dy;
                if (pcR + dx > (float) c->clip[0] && pcL + dx < (float) c->clip[2] &&
                    pcB + dy > (float) c->clip[1] && pcT + dy < (float) c->clip[3]) {
                    anyBot = true;
                    if (canIn &&
                        iR + dx > (float) c->clip[0] && iL + dx < (float) c->clip[2] &&
                        iB + dy > (float) c->clip[1] && iT + dy < (float) c->clip[3]) {
                        strictIn = true;
                    }
                }
            }
            if (!anyBot) {
                observe = false;
                quickDone = true;
            } else if (strictIn) {
                int32_t scG[10];
                if (!CtrRenderer_m0bScissor(r, scG)) {
                    observe = true;
                    quickDone = true;
                }
            }
        }
    }
    if (!quickDone) {
        float pc[4], in[4];
        if (!M0B_TC_QUICK || CtrDrawpath_twocamQuickPC(r, tpag, x, y, g, alpha, pc, t->qmemo) != CTR_TCQ_TAKEN) {
            return 0xFDu;
        }
        CtrDrawpath_twocamQuickInner(r, pc, in);
        const float outer[4] = { f->viewX + pc[0] * f->cx, f->viewY + pc[1] * f->cy, f->viewX + pc[2] * f->cx, f->viewY + pc[3] * f->cy };
        const float inner[4] = { f->viewX + in[0] * f->cx, f->viewY + in[1] * f->cy, f->viewX + in[2] * f->cx, f->viewY + in[3] * f->cy };
        if ((re->stay >> br & 1u) != 0 && !(outer[0] > f->viewX || outer[1] > f->viewY || f->viewR > outer[2] || f->viewB > outer[3])) {
            return 0xFDu;
        }
        if ((re->marginMask >> br & 1u) != 0 && !(inner[3] > f->viewY)) {
            return 0xFDu;
        }
        M0bDraw* d = &t->exc;
        uint32_t n = 0;
        for (uint32_t i = 0; t->pair.count > i && COMPOSE_MAX_PIECES > n; i++) {
            const TwoCamCamera* c = &t->pair.cam[i];
            if ((mask >> i & 1u) == 0 || !c->on || c->panel != TWOCAM_PANEL_BOTTOM) continue;
            ComposePiece* p = &d->res.own[n++];
            memset(p, 0, sizeof *p);
            p->panel = COMPOSE_PANEL_BOTTOM;
            p->op = COMPOSE_OP_TRANSLATE;
            p->dx = (float) c->dx;
            p->dy = (float) c->dy;
            p->clipRect.x0 = c->clip[0]; p->clipRect.y0 = c->clip[1];
            p->clipRect.x1 = c->clip[2]; p->clipRect.y1 = c->clip[3];
        }
        d->res.pieces = d->res.own;
        d->res.count = (uint8_t) n;
        d->refuse = 0;
        d->alpha = (uint16_t) (M0B_ALPHA_KNOWN | m0bAlphaByte(alpha));
        if (n != 0 && m0bBottomInk(r, m, d, UINT32_MAX, outer)) {
            if (!m0bBottomInk(r, m, d, UINT32_MAX, inner)) return 0xFDu;
            observe = true;
        }
    }
    nxMarkSeen(t, place, 1u);
    m0bPendLast = 0;
    e->own = 1;
    m->excReads++;
    if (active != 0) {
        m->excActive++;
        if (0 > m->excFirstActive) m->excFirstActive = (int32_t) m->excStep;
        m->excLastActive = (int32_t) m->excStep;
    }
    if (observe) {
        uint32_t status = Compose_excursionObserveBottom(&e->rec, e->lifetime, m->excStep);
        if (status == COMPOSE_MOTION_SAMPLED) { m->excObserved++; t->n.exc[M0B_TC_EXC_OBSERVED]++; }
        else m->excFault[M0B_EXC_FAULTS > status ? status : 0]++;
    }
    t->n.exc[M0B_TC_EXC_TAKEN]++;
    if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
    return mask;
}
#endif
#ifdef CTRPORT_ASG_ROLL
// The ember column's set: the last take's tag while its slot still holds these two cameras (nxAddCustomSet keeps one
// slot per camera list, so its search would answer that tag), else that search. 0: no room (NX_WHY_CAP).
static NX_M0B_COLD uint8_t nhAsgEmberColTag(NxState* nx, const TwoCamCamera* col) {
    const uint32_t li = asgEmber.colTag & 0x7Fu;
    uint8_t ctag = asgEmber.colTag;
    if (ctag == 0 || li >= nx->customSetN || nx->customSets[li].count != 2u ||
        memcmp(&nx->extraCams[nx->customSets[li].first], col, 2u * sizeof(TwoCamCamera)) != 0)
        ctag = asgEmber.colTag = nxAddCustomSet(nx, col, 2);
    return ctag;
}
#endif

// ---[ G95's draw-retired skull: its head call's receipt, mark and Top report (ctr_m0b.inc) ]---
static uint8_t nxResolveSpriteRule(NxState* nx, M0bTc* t, M0b* m, Renderer* r, const Instance* inst, bool sited, uint16_t obj,
                                   int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang, float alpha,
                                   float* outAlphaMul, NxFadeSplit* outFade, uint32_t* outWhy);
// A sited sprite's tag past the hot object rules: its object's rule or the full ask (nxResolveSpriteRule). In a G95
// interval (m->retireSkull), an ordinary tag (a camera mask or a custom set; no fade split, group run, cull, strike or
// sync) at whole alpha with no group run open is one nxDrawSprite then writes as the slice's next command
// (NX_OP_SPRITE, its call as given): that command is offered as a skull head's receipt (m0bRetireStage, which takes a
// skull's own Draw's first sprite call alone and ignores every other draw).
// (NH_R11_REACT's bodies, exfuse5198: after both draw bodies, so that no hot code moves; plain_s.cmake, late_reserve.ld)
#define NX_M0B_POST __attribute__((noinline, cold, section(".post_hot.text.neonxreact")))
static NX_M0B_POST uint8_t nxReactAsk(NxState* nx, M0bTc* t, M0b* m, Renderer* r, bool sited, uint16_t obj, int32_t tpag, float x,
                                      float y, float ox, float oy, float xs, float ys, float ang, float alpha, float* alphaMul,
                                      NxFadeSplit* fs, uint32_t* outWhy);
static NX_M0B_COLD uint8_t nxResolveSpriteMid(NxState* nx, M0bTc* t, M0b* m, Renderer* r, const Instance* inst, bool sited, uint16_t obj,
                                              int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang,
                                              float alpha, float* outAlphaMul, NxFadeSplit* outFade, uint32_t* outWhy) {
    if (__builtin_expect(m->frame.entryRows, 0)) { // (NH_R11_REACT: a reaction child's draw answered without the ask)
        const uint8_t ft = nxReactAsk(nx, t, m, r, sited, obj, tpag, x, y, ox, oy, xs, ys, ang, alpha, outAlphaMul, outFade, outWhy);
        if (ft != 0xFDu) return ft;
    }
    const uint8_t tag = nxResolveSpriteRule(nx, t, m, r, inst, sited, obj, tpag, x, y, ox, oy, xs, ys, ang, alpha, outAlphaMul, outFade,
                                            outWhy);
    if (__builtin_expect(m->retireSkull, 0) && inst != nullptr && tag < NX_TAG_NATIVE_STRIKE && nx->grpOpen == 0u &&
        *outAlphaMul == 1.0f) {
        const M0bRetireCall call = { tpag, x, y, ox, oy, xs, ys, ang, alpha };
        m0bRetireStage(m, r, inst, &call, nx->sliceGen, nx->cmdN, tag);
    }
    return tag;
}
// The adapter's mark of a received head whose own Draw then retired the skull (ctr_m0b.inc m0bRetireDestroyed). True
// when the slice it was received in is still the one recording (a drain since drew it as an ordinary sprite), the
// command at its index is still its call (NX_OP_SPRITE with no flag but rotated, the call's item, place, origin,
// scales, angle and alpha, the tag's cameras) in the instance's colour, and not marked yet; its index then joins the
// slice's marks (NxReplayArgs.retire, ascending). The command itself is left as recorded: the replay draws it as every
// NX_OP_SPRITE, and only watches it on the Split Top pass (ctr_neonx_render.inc nhRetireBegin, nhRetireEnd). A full
// list (more marks than NX_RETIRE_MAX, the adapter's heads) refuses: that skull ends as on PC.
static NX_M0B_COLD bool nxRetireMark(uint32_t slice, uint32_t index, uint8_t tag, const M0bRetireCall* call, uint32_t color) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active || nx->inFlush || slice != nx->sliceGen || index >= nx->cmdN) return false;
    NxCmd* c = &nx->cmds[index];
    bool cams = (tag & 0x80u) == 0 ? c->mask == tag && c->customIdx == 0 : c->mask == 0x80u && c->customIdx == (uint8_t) (tag & 0x7Fu);
    if (c->op != NX_OP_SPRITE || (c->flags & (uint8_t) ~NX_SPRITE_ROTATED) != 0 || !cams || c->tpag != call->tpag || c->color != color ||
        c->a != call->x || c->b != call->y || c->c != call->ox || c->d != call->oy || c->e != call->xs || c->f != call->ys ||
        c->g != call->angle || c->h != call->alpha)
        return false;
    uint32_t at = nx->retireN;
    if (at >= NX_RETIRE_MAX) return false;
    while (at > 0u && nx->retire[at - 1u] >= index) {
        if (nx->retire[at - 1u] == index) return false;
        at--;
    }
    for (uint32_t k = nx->retireN; k > at; k--) nx->retire[k] = nx->retire[k - 1u];
    nx->retire[at] = (uint16_t) index;
    nx->retireN++;
    return true;
}
// The replay's report of a marked command drawn on Top (ctr_neonx_render.inc nhRetireEnd): during this recorder's
// drain (inFlush, before the slice's number moves on), by the command's index in the slice.
NX_M0B_COLD void CtrNeonX_retireShown(uint32_t index) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->inFlush || m0bState == nullptr || index >= nx->cmdN) return;
    m0bRetireShown(m0bState, nx->sliceGen, index);
}

static NX_M0B_COLD uint8_t nxResolveSpriteRule(NxState* nx, M0bTc* t, M0b* m, Renderer* r,
                                              const Instance* inst, bool sited, uint16_t obj,
                                              int32_t tpag, float x, float y, float ox, float oy,
                                              float xs, float ys, float ang, float alpha,
                                              float* outAlphaMul,
                                              NxFadeSplit* outFade, uint32_t* outWhy) {
    // A repeat_once placement stays the cameras' own, refused before any credit (nhEvalRule's 0xFE, the slow
    // resolve's own test)
    float bLeft = x, bRight = x + 1.0f, bTop = y, bBot = y;
    bool exactBox = false;
    bool haveEnv = false;
    uint32_t fmMask = CtrNeonX_mask;
#ifdef CTRPORT_ASG_ROLL
    // D1's ember, in its Neon-X form. Admitted at the
    // object rule's construction (a miss: the object's rule behind the active generation, the only place the draw's
    // object is compared with the ember's) and dispatched from that rule after (its kind; nxDrawSprite's hot kinds
    // never hold it), only while the selector is on. TAKE: the column's fixed two-camera set (nxDrawSprite's nxRoomFor
    // keeps TWOCAM_MAX sets free), counted here, past every refusal; a set refused all the same is the cameras' own
    // call (CtrAsgEmber_drawSprite, the slot's entry, which draws and counts the column itself). RULED and MARGIN:
    // Neon-H's own resolve, uncached (the ember rule stays), counted unless it hands the draw to that same entry.
    uint32_t asgWay = ASG_NX_NONE;
    if (__builtin_expect(ASG_EMBER_ON(), 0) && sited && inst != nullptr) {
        const uint32_t agen = nxActiveRuleGen(nx);
        const bool asgHit = (fmMask & NX_OBJ_PERSIST) != 0 && nx->objGen[obj] == agen;
        if (asgHit ? nx->objRule[obj].kind == NX_OR_ASG_EMBER
                   : inst->objectIndex == asgEmber.object && obj == (uint16_t) inst->objectIndex) {
            const TwoCamCamera* col = nullptr;
            asgWay = CtrAsgEmber_nxWay(r, tpag, y, ox, oy, xs, ys, &col);
            if (asgWay != ASG_NX_NONE && (fmMask & NX_OBJ_PERSIST) != 0 && !asgHit) {
                NxObjRule* rule = &nx->objRule[obj];
                memset(rule, 0, sizeof(*rule));
                rule->kind = NX_OR_ASG_EMBER;
                rule->flags = 8u;
                nx->objGen[obj] = agen;
            }
            if (asgWay == ASG_NX_TAKE) {
                uint8_t ctag = nhAsgEmberColTag(nx, col);
                if (ctag == 0) return *outWhy = NX_WHY_CAP, 0xFEu;
                if ((fmMask & NX_STAT_LOG) != 0) nx->stats.customCmds++;
                CtrAsgEmber_nxCount(asgWay);
                return ctag;
            }
        }
    }
    if (sited && asgWay == ASG_NX_NONE && (fmMask & NX_OBJ_PERSIST) != 0) {
#else
    if (sited && (fmMask & NX_OBJ_PERSIST) != 0) {
#endif
        uint32_t rgen = nxActiveRuleGen(nx);
        if (nx->objGen[obj] == rgen) {
            const NxObjRule* rule = &nx->objRule[obj];
            uint8_t tg;
            if (rule->kind == NX_OR_RES_ROW) {
                if (!haveEnv) haveEnv = nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, ang, &bLeft, &bTop, &bRight, &bBot, &exactBox);
                tg = nhEvalV3Rule(nx, t, m, inst, COMPOSE_CALL_SPRITE, rule->place0, rule->place1, rule->flags, &rule->v3,
                                  bLeft, bTop, bRight, bBot, haveEnv, exactBox, outAlphaMul, outFade);
            } else {
                tg = nhEvalRule(nx, t, m, r, inst, rule->kind, rule->mask0, rule->mask1,
                                rule->flags, rule->place0, rule->place1, rule->custSlot, rule->marginMask,
                                rule->minLandRow, rule->auxGen, rule->line0, rule->line1,
                                tpag, y, ox, oy, xs, ys, ang, outAlphaMul, outFade);
            }
            if (tg == 0xFEu) return *outWhy = NX_WHY_REPEAT, 0xFEu;
            if (tg != 0xFDu) return tg;
        }
        uint32_t sk = m0bTcFastKey(m, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, tpag);
        const NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
        if (sr->gen == rgen && sr->obj == obj && sr->key == sk) {
            uint8_t tg = 0xfdu;
            if (sr->kind == NX_OR_NATIVE_STRIKE) {
                if (!haveEnv) haveEnv = nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, ang, &bLeft, &bTop, &bRight, &bBot, &exactBox);
                if (nhStayMarginOk(&m->frame, (sr->flags & 1u) != 0u, (sr->flags & 2u) != 0u,
                                   bLeft, bTop, bRight, bBot, haveEnv, exactBox)) {
                    *outWhy = sr->place0;
                    return NX_TAG_NATIVE_STRIKE;
                }
            } else if (sr->kind == NX_OR_RES_ROW) {
                if (!haveEnv) haveEnv = nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, ang, &bLeft, &bTop, &bRight, &bBot, &exactBox);
                tg = nhEvalV3Rule(nx, t, m, inst, COMPOSE_CALL_SPRITE, sr->place0, sr->place1, sr->flags, &sr->v3,
                                  bLeft, bTop, bRight, bBot, haveEnv, exactBox, outAlphaMul, outFade);
            } else {
                tg = nhEvalRule(nx, t, m, r, inst, sr->kind, sr->mask0, sr->mask1,
                                sr->flags, sr->place0, sr->place1, 0xFFu, sr->marginMask,
                                sr->minLandRow, sr->auxGen, sr->line0, sr->line1,
                                tpag, y, ox, oy, xs, ys, ang, outAlphaMul, outFade);
            }
            if (tg == 0xFEu) return *outWhy = NX_WHY_REPEAT, 0xFEu;
            if (tg != 0xFDu) return tg;
        } else if (sited && __builtin_expect((fmMask & NH_EXC_FIX) != 0u && m->excOn && obj < COMPOSE_MAX_OBJECTS && m0bTcExcTracked(m, obj), 0)) {
#ifndef CTRPORT_DRAWCHECK
            uint8_t etg = nhTryFastExcSprite(nx, t, m, r, inst, obj, tpag, x, y, ox, oy, xs, ys, ang, alpha);
            if (etg != 0xFDu) return etg;
#endif
            // Drawcheck keeps the excursion on the full ask, not V3 rule learning.
        } else if ((fmMask & NH_RULE_V3) != 0 && nx->objGen[obj] != rgen) {
            if (!haveEnv) haveEnv = nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, ang, &bLeft, &bTop, &bRight, &bBot, &exactBox);
            uint8_t tg = nhTryLearnV3Rule(nx, t, m, inst, obj, COMPOSE_CALL_SPRITE, tpag,
                                          bLeft, bTop, bRight, bBot, haveEnv, exactBox, outAlphaMul, outFade, outWhy);
            if (tg != 0xFDu) return tg;
        }
#ifndef CTRPORT_DRAWCHECK
    } else if (sited && __builtin_expect((fmMask & NH_EXC_FIX) != 0u && m->excOn && obj < COMPOSE_MAX_OBJECTS && m0bTcExcTracked(m, obj), 0)) {
        uint8_t etg = nhTryFastExcSprite(nx, t, m, r, inst, obj, tpag, x, y, ox, oy, xs, ys, ang, alpha);
        if (etg != 0xFDu) return etg;
#endif
    }
    if (!haveEnv && ang == 0.0f) {
        haveEnv = nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, 0.0f, &bLeft, &bTop, &bRight, &bBot, &exactBox);
    }
#ifdef CTRPORT_ASG_ROLL
    const bool cacheObj = sited && asgWay == ASG_NX_NONE;
#else
    const bool cacheObj = sited;
#endif
    float sbox[4] = { bLeft, bTop, bRight, bBot };
    uint8_t unusedFill;
    const uint8_t tag = nxResolveSpriteAsk(nx, t, m, r, tpag, x, y, ox, oy, xs, ys, ang, alpha,
                                           haveEnv && exactBox ? sbox : nullptr, NX_ALLOW_FADE,
                                           cacheObj, obj, &unusedFill, outAlphaMul, outFade, outWhy);
#ifdef CTRPORT_ASG_ROLL
    if (asgWay != ASG_NX_NONE && tag != 0xFEu) CtrAsgEmber_nxCount(asgWay);
#endif
    return tag;
}

// ---[ Phase 1 compact deferred recorder vtable entries ]---

NX_M0B_INL void nxPushMask(NxCmd* c, uint8_t tag) {
    if ((tag & 0x80u) == 0) { c->mask = tag; c->customIdx = 0; }
    else { c->mask = 0x80u; c->customIdx = (uint8_t) (tag & 0x7Fu); }
}

NX_M0B_INL void nhProfSyncNote(NxProf* prof, const Renderer* r, uint32_t callBucket, uint64_t dt) {
    if (__builtin_expect(prof == nullptr, 1)) return;
    prof->sumSyncPrev += dt;
    prof->fSync += dt;
    prof->syncCallCnt[callBucket & 7u]++;
    uint16_t co = nhCurObj(r);
    if (co < NX_MAX_OBJS) { prof->objSyncCnt[co]++; prof->objSyncTicks[co] += dt; }
}

// The untracked, turned whole-sprite case of m0bTcOperands. It has no excursion
// operand and cannot take the frame quad test. Read the normal live renderer bounds.
static NX_M0B_COLD bool omegaOperands(const ComposeFrame* f, const TwoCamDrawSite* ds, const M0bTcDraw* q,
                                     ComposeOperands* op) {
    float b[4];
    if (m0bSpriteBox(b, q->r, q->tpag, q->x, q->y, q->g[0], q->g[1], q->g[2], q->g[3], q->g[4],
                     q->alpha) != COMPOSE_BOUNDS_ACTUAL) return false;
    const float* w = q->r->gmlMatrices[MATRIX_WORLD].m;
    bool plain = w[0] == 1.0f && w[1] == 0.0f && w[4] == 0.0f && w[5] == 1.0f && w[12] == 0.0f && w[13] == 0.0f;
    const Instance* inst = ds->instance;
    bool known = inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex;
    *op = (ComposeOperands) { .x = q->x, .y = q->y, .instY = known ? (float) inst->y : 0.0f,
                              .landed = known && CtrM0b_landed(inst) };
    op->boundsKind = (uint8_t) m0bRuleBounds(COMPOSE_BOUNDS_ACTUAL, b, plain, 0.0f, 0.0f, op->bounds);
    m0bEntryOperands(f, known ? inst : nullptr, op);
    return op->boundsKind == COMPOSE_BOUNDS_ACTUAL;
}

// Record the whole resolved draw or let the immediate path do all of it. Each copy uses the full rotated
// sprite and its own scissor (including two Bottom clips), never cropped texture coordinates.
static NX_M0B_COLD bool nxRecordOmegaRepeat(NxState* nx, M0bTc* t, M0b* m, Renderer* r, int32_t item,
                                          float x, float y, float ox, float oy, float xs, float ys, float ang,
                                          uint32_t color, float alpha) {
    const ComposeFrame* f = &m->frame;
    if (nx->grpOpen || nx->logicalArmed || !nx->curState.plainWorld || f->route != COMPOSE_ROUTE_COMPOSED ||
        f->observersRuntime || m->refused) return false;

    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, item, x, y, alpha, 1);
    q.kind = M0B_TC_G_SPRITE;
    q.g[0] = ox; q.g[1] = oy; q.g[2] = xs; q.g[3] = ys; q.g[4] = ang;
    TwoCamDrawSite ds = {0};
    m0bTcSite(&q, &ds);
    ComposeOperands op;
    if (ds.site.object < NX_MAX_OBJS && m0bTcExcTracked(m, (uint16_t) ds.site.object)) return false;
    CtrOmega_basis.enabled = true;
    bool actual = ang != 0.0f ? omegaOperands(f, &ds, &q, &op)
                             : m0bTcOperands(&ds, &op) && !q.excFault && op.boundsKind == COMPOSE_BOUNDS_ACTUAL;
    CtrOmega_basis.enabled = false;
    if (!actual) return false;

    const Instance* inst = ds.instance;
    ComposeTarget target = { COMPOSE_TARGET_APPLICATION, {0, 0, 0}, 0u };
    ComposeResolved res;
    Compose_resolve(f, &ds.site, inst ? (uint32_t) inst->instanceId : 0u, &op, &target, &m->cls, t->seq, &res);
    if ((res.status != COMPOSE_RESOLVED_OK && res.status != COMPOSE_RESOLVED_CULLED) ||
        res.clears || nx->rbFrame || res.landed || res.dynamic ||
        res.count > COMPOSE_MAX_PIECES || (res.writes & COMPOSE_WRITE_REFUSED) ||
        (res.resolver != 0xffffu && Compose_caseExtend(f->interval, res.resolver) != COMPOSE_EXTEND_NONE)) return false;

    const float rows[2] = { (op.bounds[1] - f->viewY) * f->icy, (op.bounds[3] - f->viewY) * f->icy };
    TwoCamCamera cams[2 * COMPOSE_MAX_PIECES];
    ComposeRepeatCopy copies[COMPOSE_REPEAT_MOST];
    unsigned n = 0;
    for (unsigned k = 0; k < res.count; k++) {
        const ComposePiece* p = &res.pieces[k];
        if (p->op != COMPOSE_OP_TRANSLATE || p->panel > COMPOSE_PANEL_BOTTOM || p->alpha != 255 ||
            (p->flags & (COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS)) ||
            !(p->dx >= -32768 && p->dx <= 32767) || p->dx != (int16_t) p->dx ||
            !(p->dy >= -32768 && p->dy <= 32767) || p->dy != (int16_t) p->dy) return false;
        bool repeat = (p->flags & COMPOSE_PIECE_REPEAT) != 0;
        unsigned count = repeat ? Compose_repeatCopies(f, p, rows, copies) : 1u;
        if (!count || count > 2) return false;
        for (unsigned j = 0; j < count; j++) {
            CtrPlacePiece piece;
            if (!repeat) m0bRulePiece(p, &piece);
            else if (!m0bRuleRepeatCopy(p, &copies[j], &piece)) return false;
            if (piece.clip[0] >= piece.clip[2] || piece.clip[1] >= piece.clip[3] ||
                (p->panel == COMPOSE_PANEL_TOP && (piece.clip[0] < 40 || piece.clip[2] > 360))) return false;
            TwoCamCamera* c = &cams[n++];
            c->on = 1;
            c->panel = p->panel;
            c->dx = (int16_t) p->dx;
            c->dy = (int16_t) piece.m[5];
            memcpy(c->clip, piece.clip, sizeof c->clip);
        }
    }
    // Reserve for the worst case: no descriptors shared. No writes or credits before every copy fits.
    if (nx->cmdN + n + NX_SHARP_RESERVE(nx) > NX_MAX_CMDS ||
        nx->customSetN + n > NX_MAX_CUSTOM_SET || nx->extraCamN + n > NX_MAX_EXTRA_CAMS)
        return false;
    // Fold only this call's copies. The collector keeps their order on each panel,
    // including both Bottom clips. Larger sets keep the one-command-per-copy path.
    bool fold = n > 1u && n <= TWOCAM_MAX;
    unsigned slots = fold ? 1u : n;
    for (unsigned i = 0; i < slots; i++) {
        uint8_t tag = fold ? nxAddCustomSet(nx, cams, n) : nxAddCustomSet(nx, &cams[i], 1);
        unsigned ci = nx->cmdN++;
        NxCmd* cmd = &nx->cmds[ci];
        cmd->op = NX_OP_SPRITE;
        nxPushMask(cmd, tag);
        cmd->flags = NX_SPRITE_TERMINAL | (ang != 0.0f ? NX_SPRITE_ROTATED : 0u);
        cmd->tpag = item; cmd->color = color;
        cmd->a = x; cmd->b = y; cmd->c = ox; cmd->d = oy;
        cmd->e = xs; cmd->f = ys; cmd->g = ang; cmd->h = alpha;
        nxBucketPush(nx, ci, cmd->op, cmd->mask, cmd->customIdx);
    }
    // Admitted readers with rbFrame == 0 read the native Top image at Step. Preserve their full observer credit.
    Compose_commit(&m->cls, f, &res);
    CtrNeonX_clearUtkRun();
    return true;
}

// A translated piece as a plain sprite under its own camera: the piece's whole-pixel offset and clip; its fraction moves
// the sprite. False only when the custom sets are full, which the caller's room check rules out.
static NX_M0B_COLD bool nhPushPieceSprite(NxState* nx, const ComposeFrame* f, const ComposePiece* p, int32_t tpag, float x,
                                          float y, float ox, float oy, float xs, float ys, float ang, uint32_t color,
                                          float ea, uint8_t flags) {
    float idxf = floorf(p->dx), idyf = floorf(p->dy);
    if (idxf < -32768.0f || idxf > 32767.0f || idyf < -32768.0f || idyf > 32767.0f) return false;
    TwoCamCamera cam;
    cam.on = 1u;
    cam.panel = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
    cam.dx = (int16_t) idxf;
    cam.dy = (int16_t) idyf;
    cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
    cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
    uint8_t tg = nxAddCustomSet(nx, &cam, 1u);
    if (tg == 0u) return false;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_SPRITE;
    nxPushMask(c, tg);
    c->flags = flags;
    c->tpag = tpag; c->color = color;
    c->a = x + (p->dx - idxf) * f->cx; c->b = y + (p->dy - idyf) * f->cy; c->c = ox; c->d = oy;
    c->e = xs; c->f = ys; c->g = ang; c->h = ea;
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    return true;
}

// A piece a panel shows: on that panel, with alpha and a clip that has a pixel.
NX_M0B_INL bool nhPieceOn(const ComposePiece* p, uint32_t panel) {
    return p->panel == panel && p->alpha != 0u && p->clipRect.x0 < p->clipRect.x1 && p->clipRect.y0 < p->clipRect.y1;
}

// Two pieces of one draw one camera can show: the same clip and alpha (their offsets may differ).
NX_M0B_INL bool nhSameRun(const ComposePiece* a, const ComposePiece* b) {
    return a->alpha == b->alpha && a->clipRect.x0 == b->clipRect.x0 && a->clipRect.y0 == b->clipRect.y0 &&
           a->clipRect.x1 == b->clipRect.x1 && a->clipRect.y1 == b->clipRect.y1;
}

// Whether a draw's pieces have a run for nhPushChainRun: two pieces a panel shows one after the other (its others
// between them) that one camera can show.
static NX_M0B_COLD bool nhHasChainRun(const ComposePiece* pieces, uint32_t cnt) {
    for (uint32_t pnl = 0; pnl < COMPOSE_PANELS; pnl++) {
        const ComposePiece* prev = nullptr;
        for (uint32_t k = 0; k < cnt; k++) {
            const ComposePiece* p = &pieces[k];
            if (!nhPieceOn(p, pnl)) continue;
            if (prev != nullptr && nhSameRun(prev, p)) return true;
            prev = p;
        }
    }
    return false;
}

// A run of a chain's copies (nhTryDeferRoutedSprite): pieces run[0..n) of one draw, all on one panel under one clip and
// alpha, in the draw's order, as one NX_OP_PLAIN_BATCH under the first copy's camera (its whole-pixel offset, the clip).
// A copy's position is nhPushPieceSprite's (the draw's position plus the copy's fraction) moved by the whole pixels
// from the camera's offset to its own, so the first copy's is nhPushPieceSprite's exactly. A run of one copy is that
// plain sprite. False only when the custom sets are full, which the caller's room check rules out.
static NX_M0B_COLD bool nhPushChainRun(NxState* nx, const ComposeFrame* f, const ComposePiece* pieces, const uint8_t* run,
                                       uint32_t n, int32_t tpag, float x, float y, float ox, float oy, float xs,
                                       float ys, float ang, uint32_t color, float alpha, uint8_t flags) {
    const ComposePiece* p = &pieces[run[0]];
    float ea = p->alpha == 255u ? alpha : alpha * ((float) p->alpha * (1.0f / 255.0f));
    if (n == 1u) return nhPushPieceSprite(nx, f, p, tpag, x, y, ox, oy, xs, ys, ang, color, ea, flags);
    float idxf = floorf(p->dx), idyf = floorf(p->dy);
    if (idxf < -32768.0f || idxf > 32767.0f || idyf < -32768.0f || idyf > 32767.0f) return false;
    TwoCamCamera cam;
    cam.on = 1u;
    cam.panel = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
    cam.dx = (int16_t) idxf;
    cam.dy = (int16_t) idyf;
    cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
    cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
    uint8_t tg = nxAddCustomSet(nx, &cam, 1u);
    if (tg == 0u) return false;
    uint32_t ao = nx->auxN;
    for (uint32_t i = 0; i < n; i++) {
        const ComposePiece* q = &pieces[run[i]];
        float qx = floorf(q->dx), qy = floorf(q->dy);
        nx->aux[ao + 2u * i] = x + (q->dx - qx) * f->cx + (qx - idxf) * f->cx;
        nx->aux[ao + 2u * i + 1u] = y + (q->dy - qy) * f->cy + (qy - idyf) * f->cy;
    }
    nx->auxN = ao + 2u * n;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_PLAIN_BATCH;
    nxPushMask(c, tg);
    c->flags = 0u;
    c->tpag = tpag; c->color = color;
    c->a = ox; c->b = oy; c->c = xs; c->d = ys; c->e = ang;
    c->u0 = ao; c->u1 = n; c->h = ea;
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    return true;
}

#ifndef CTRPORT_M0B_T1
static bool nxStrikeOn = true;
static NX_M0B_COLD bool nxStrikeIniSet(int on) {
    if (on != 0 && on != 1) return false;
    nxStrikeOn = on != 0;
    logInfo("neonx: compose_bolt_native = %d\n", on);
    return true;
}
#else
#define nxStrikeOn true
#endif

static NX_M0B_COLD void nxStrikeReport(NxState* nx) {
    // Only G255 can declare this action; the next report may already be for G256.
#ifndef CTRPORT_M0B_T1
    if (!(nx->strikeBodies | nx->strikeFlashes | nx->strikeCapacity | nx->strikeRefused)) return;
    logInfo("neonx: room %d group %d bolt body=%u flash=%u refused(cap=%u other=%u)\n",
            306, 255, (unsigned) nx->strikeBodies, (unsigned) nx->strikeFlashes,
            (unsigned) nx->strikeCapacity, (unsigned) nx->strikeRefused);
    nx->strikeBodies = nx->strikeFlashes = 0u;
#else
    if (!(nx->strikeCapacity | nx->strikeRefused)) return;
    logWarn("neonx: room %d group %d Shocker Breaker Top continuation refused (capacity=%u other=%u)\n",
            306, 255, (unsigned) nx->strikeCapacity, (unsigned) nx->strikeRefused);
#endif
    nx->strikeCapacity = nx->strikeRefused = 0u;
}

NX_M0B_INL bool nxStrikeDraw(const Renderer* r, const Instance* owner, float alpha) {
    const VMContext* vm = r->runner != nullptr ? r->runner->vmContext : nullptr;
    return nxStrikeOn && alpha > 0.0f && owner != nullptr && vm != nullptr &&
           vm->currentEventType == EVENT_DRAW && vm->currentEventSubtype == 0;
}

// The existing rule was bypassed (e.g. BoxEdge or a target change). Read it without a stock credit;
// the ordinary camera call will resolve and credit Bottom exactly once.
static NX_M0B_COLD int nxStrikeBypassCold(const NxState* nx, const M0b* m, Renderer* r, const Instance* owner,
                                          uint8_t call, int32_t item, float alpha) {
    if (nx->inFlush || m == nullptr || !nxStrikeDraw(r, owner, alpha)) return -1;
    uint16_t obj;
    if (!m0bTcFastObj(m, r->runner->vmContext, owner, &obj)) return -1;
    const ComposeSite site = { .object = obj, .event = COMPOSE_EVENT_DRAW, .call = call, .asset = (int16_t) m0bSpriteOf(m, item) };
    ComposeSpecRuleEx ex;
    if (!Compose_specRuleEx(&m->frame, &site, &ex) || ex.kind != COMPOSE_SPEC_RULE_NATIVE_STRIKE) return -1;
    return ex.place[0] | (ex.stay != 0u ? 256 : 0) | (ex.offers != 0u ? 512 : 0);
}

// Only a scene that declares a native strike row selects the cold lookup (nxBeginFrame reads it from the admitted
// interval at the frame boundary): every other bypassed draw (a sync, a group run, a draw outside the recorded view)
// stays out of it.
NX_M0B_INL int nxStrikeBypass(const NxState* nx, const M0b* m, Renderer* r, const Instance* owner,
                              uint8_t call, int32_t item, float alpha) {
    if (__builtin_expect(!nx->strikeScene, 1)) return -1;
    return nxStrikeBypassCold(nx, m, r, owner, call, item, alpha);
}

// Continue the accepted Bottom placement, not the actor plane. Preserve source phase through the real hinge rows.
static NX_M0B_COLD void nxRecordStrike(NxState* nx, const M0b* m, M0bTcDraw* q, const Instance* owner,
                                       uint32_t color, uint8_t place) {
    const ComposeFrame* f = &m->frame;
    const ComposePlacement* pl = &f->placements[place];
    if (!nx->curState.plainWorld || nx->grpOpen || pl->count != 1 ||
        (pl->flags & (COMPOSE_WRITE_LOST | COMPOSE_WRITE_GATED | COMPOSE_WRITE_REFUSED))) goto refused;
    const ComposePiece* p = &f->pieces[pl->first];
    if (p->panel != COMPOSE_PANEL_BOTTOM || p->op != COMPOSE_OP_TRANSLATE || p->alpha != 255 || p->dx != 0.0f ||
        !(p->dy >= INT16_MIN && p->dy <= INT16_MAX - 240 - f->hingeRows) || p->dy != (int16_t) p->dy ||
        p->clipRect.y0 != 0 || (p->flags & (COMPOSE_PIECE_GATED | COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_SEAM_MIRROR))) goto refused;
    NxQBox qb = {0};
    nhQBounds(q, &qb);
    if (qb.kind != COMPOSE_BOUNDS_ACTUAL) goto refused;
    const ComposeRect* clip = &p->clipRect;
    if (!((qb.b[2] - f->viewX) * f->icx > clip->x0 && (qb.b[0] - f->viewX) * f->icx < clip->x1 &&
          p->dy + (qb.b[3] - f->viewY) * f->icy > clip->y0 && p->dy + (qb.b[1] - f->viewY) * f->icy < clip->y1)) return;
    const TwoCamCamera sky = { .on = 1, .panel = TWOCAM_PANEL_TOP, .dx = 40, .dy = (int16_t) p->dy + 240 + f->hingeRows,
                               .clip = { 40 + clip->x0, 0, 40 + clip->x1, 240 } };
    const float skyY = f->viewY - sky.dy * f->cy;
    const bool body = q->kind == M0B_TC_G_SPRITE;
    const float ys = q->g[3];
    NxRepeatPart part = nullptr;
    uint32_t spans = 1;
    if (body) {
        const Tpag* pages = &q->r->dataWin->tpag;
        if ((uint32_t) q->tpag >= pages->count || q->g[4] != 0.0f || q->g[0] != 16.0f || q->g[1] != 0.0f ||
            !(q->g[2] > 0.0f) || ys != 2.0f) goto refused;
        const TexturePageItem* item = &pages->items[q->tpag];
        if (item->sourceWidth != NX_STRIKE_W || item->targetWidth != NX_STRIKE_W || item->sourceHeight != NX_STRIKE_H ||
            item->targetHeight != NX_STRIKE_H || item->targetX != 1u || item->targetY != 0u) goto refused;
        part = nx->inner->drawSpritePart;
        if ((nx->term.nativeRepeat != nullptr && nx->term.nativeRepeat != part) ||
            CtrNeonX_terminal(q->r, NX_SLOT_P, (const void*) part, owner, q->tpag) != NX_TERM_OK) goto refused;
        for (int row = NX_STRIKE_FIRST; q->y + row * ys > skyY; row -= NX_STRIKE_PERIOD)
            if (++spans > NX_STRIKE_MAX_SPANS) goto refused;
    } else if (!(q->g[1] > q->y)) goto refused;

    // Keep one command free for stock; nothing to roll back on refusal. No direct drain.
    const uint8_t tag = nx->cmdN + 2u <= NX_MAX_CMDS ? nxAddCustomSet(nx, &sky, 1) : 0;
    if (!tag) { nx->strikeCapacity++; return; }
    const uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    nxPushMask(c, tag);
    c->flags = 0; c->color = color; c->h = q->alpha; c->e = 0; c->u0 = 0;
    if (body) {
        nx->term.nativeRepeat = part;
        c->op = NX_OP_NATIVE_REPEAT; c->tpag = q->tpag; c->u1 = spans;
        c->a = q->x + (1.0f - q->g[0]) * q->g[2]; c->b = q->y; c->c = q->g[2]; c->d = ys;
#ifndef CTRPORT_M0B_T1
        nx->strikeBodies++;
#endif
    } else {
        c->op = NX_OP_RECT; c->tpag = 0; c->u1 = 0;
        // One native row above the scissor keeps the first row covered after grid rounding.
        c->a = q->x; c->b = skyY - f->cy; c->c = q->g[0]; c->d = q->g[1];
#ifndef CTRPORT_M0B_T1
        nx->strikeFlashes++;
#endif
    }
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    return;
refused:
    nx->strikeRefused++;
}

static NX_M0B_COLD void nxStrikeSprite(NxState* nx, const M0b* m, Renderer* r, const Instance* owner, int32_t item,
                                      float x, float y, float ox, float oy, float xs, float ys, float ang,
                                      uint32_t color, float alpha, uint32_t placement) {
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, item, x, y, alpha, 1);
    q.kind = M0B_TC_G_SPRITE;
    q.g[0] = ox; q.g[1] = oy; q.g[2] = xs; q.g[3] = ys; q.g[4] = ang;
    if (placement >= 256u) {
        NxQBox qb = {0};
        nhQBounds(&q, &qb);
        const bool exact = qb.kind == COMPOSE_BOUNDS_ACTUAL;
        if (!nhStayMarginOk(&m->frame, (placement & 256u) != 0u, (placement & 512u) != 0u,
                           qb.b[0], qb.b[1], qb.b[2], qb.b[3], exact, exact)) return;
    }
    nxRecordStrike(nx, m, &q, owner, color, (uint8_t) placement);
}

static NX_M0B_COLD uint8_t nxStrikeRect(NxState* nx, M0bTc* t, M0b* m, M0bTcDraw* q, const Instance* owner,
                                       uint8_t place, uint32_t allow, float* am, NxFadeSplit* fade) {
    const uint8_t tag = nhLookupPlace(nx, t, place, am, fade);
    if ((allow & NX_STRIKE_FLASH_RECT) != 0 && nxStrikeDraw(q->r, owner, q->alpha)) {
        if (tag < NX_TAG_NATIVE_STRIKE) nxRecordStrike(nx, m, q, owner, 0xffffffu, place);
        else if (tag == 0xfcu) nx->strikeRefused++;
    }
    return tag;
}
// NH_R11_REACT, the strip join: a reaction child's routed REPEAT piece (G81's blast
// columns) whose copies would open a new NX_OP_STRIPS under a new one-camera set instead extends the slice's last
// command, when it is another REPEAT strip from this path with the same camera bytes (panel, dx, dy, clip), tpag,
// colour, alpha and scale, and its copies end exactly at the aux end. Every call is still admitted, resolved and
// committed as stock; only its emission joins the strip before it, in order. nxReplayStrips draws a strip's copies
// in order, and its tile-major batch already refuses copies whose rows overlap.
static NX_M0B_POST uint32_t nxStripJoinAt(const NxState* nx, const TwoCamCamera* cam, int32_t tpag, uint32_t color, float ea,
                                          uint32_t rn, float xs, float ys) {
    if (nx->cmdN == 0u) return UINT32_MAX;
    uint32_t pi = nx->cmdN - 1u;
    const NxCmd* prev = &nx->cmds[pi];
    if (prev->op != NX_OP_STRIPS || prev->flags != (1u | NX_STRIPS_REACT) ||
        prev->mask != 0x80u || prev->u0 + prev->u1 * 8u != nx->auxN || nx->logicalArmed != 0u || nxLogicalSkipIsSet(nx, pi) ||
        prev->tpag != tpag || prev->color != color || prev->h != ea || prev->u1 + rn > 640u)
        return UINT32_MAX;
    // Smart's fine filter is selected once for the whole command, not separately for each copy.
    const float* first = &nx->aux[prev->u0];
    if (first[6] != xs || first[7] != ys) return UINT32_MAX;
    const NxCustomSet* cs = &nx->customSets[prev->customIdx];
    return cs->count == 1u && memcmp(&nx->extraCams[cs->first], cam, sizeof(*cam)) == 0 ? pi : UINT32_MAX;
}
// Whether obj is one of the frame's reaction objects (a frame with entrant rows: ComposeFrame.reactObjects).
NX_M0B_INL bool nxReactObj(const ComposeFrame* f, uint16_t obj) {
    for (uint32_t i = 0; f->reactCount > i && COMPOSE_MAX_REACTS > i; i++)
        if (f->reactObjects[i] == obj) return true;
    return false;
}
// Whether the routed take joins obj's strips (the switch on, obj a reaction object of a frame with entrant rows).
static NX_M0B_POST bool nxStripJoins(const ComposeFrame* f, uint16_t obj) {
    return (CtrAsr_spikeOff & NH_R11_REACT) == 0u && nxReactObj(f, obj);
}

// NH_DEFER_ROUTE: defer routed sprites without triggering nxFlushNow (0-piece drop, COMPOSE_PIECE_REPEAT -> STRIPS,
// and plain/fractional COMPOSE_OP_TRANSLATE, e.g. two_endpoint). Called past the admission, with room made, never for
// a SOUL's draw; every refusal comes before the commit.
static NX_M0B_COLD bool nhTryDeferRoutedSprite(NxState* nx, M0bTc* t, M0b* m, Renderer* r,
                                               int32_t tpag, float x, float y, float ox, float oy,
                                               float xs, float ys, float ang, uint32_t color, float alpha, uint8_t flags) {
    // (an armed reader frame's sprite entry never asks: its logical copy is the entry's)
    if ((CtrNeonX_mask & NH_DEFER_ROUTE) == 0 || !nx->curState.plainWorld ||
        m->frame.route != COMPOSE_ROUTE_COMPOSED || (m->frame.observersRuntime != 0 && nx->rbFrame == 0u)) {
        return false;
    }
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = M0B_TC_G_SPRITE;
    q.g[0] = ox; q.g[1] = oy; q.g[2] = xs; q.g[3] = ys; q.g[4] = ang;
    float bL = x, bT = y, bR = x, bB = y;
    bool exactBox = false;
    bool hasEnv = nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, ang, &bL, &bT, &bR, &bB, &exactBox);
    uint16_t co = nhCurObj(r);
    bool keepSpr = (CtrNeonX_mask & NH_EXC_FIX) != 0u && m->excOn && co < COMPOSE_MAX_OBJECTS && m0bTcExcTracked(m, co);
    if (hasEnv && exactBox && !keepSpr) {
        M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, 0.0f, 0.0f, bL, bT, bR, bB);
    }
    TwoCamDrawSite ds;
    memset(&ds, 0, sizeof(ds));
    m0bTcSite(&q, &ds);
    if (ds.site.object < NX_MAX_OBJS && m0bTcExcTracked(m, (uint16_t) ds.site.object)) return false;
    ComposeOperands op;
    if (!m0bTcOperands(&ds, &op)) return false;
    if (q.excFault != 0) return false;
    const Instance* inst = (const Instance*) ds.instance;
    uint32_t instId = inst != nullptr ? (uint32_t) inst->instanceId : 0u;
    ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0u };
    ComposeResolved res;
    Compose_resolve(&m->frame, &ds.site, instId, &op, &target, &m->cls, t->seq, &res);
    if (res.status == COMPOSE_RESOLVED_INVALID_EXCURSION || res.status == COMPOSE_RESOLVED_PASS ||
        res.clears != 0 || res.source != COMPOSE_SOURCE_NONE || res.observers != 0 ||
        (res.writes & COMPOSE_WRITE_REFUSED) != 0) {
        return false;
    }
    if (res.resolver != 0xFFFFu && Compose_caseExtend(m->frame.interval, res.resolver) != COMPOSE_EXTEND_NONE) {
        return false;
    }
    const ComposeFrame* f = &m->frame;
    uint32_t cnt = res.count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res.count;

    // Case 1: culled to 0 pieces (kills all 5,888 syncs of Asgore's fake spears in G100!).
    if (cnt == 0u) {
        Compose_commit(&m->cls, f, &res);
        if (res.landed != 0) m0bTcLand(&ds);
        CtrNeonX_clearUtkRun();
        return true;
    }

    // Validate all pieces before mutating nx buffers.
    bool anyRepeat = false;
    bool allGroup = true;
    uint8_t grpMask = 0u;
    int16_t grpClip[4] = { 0, 0, 0, 0 };
    for (uint32_t k = 0; k < cnt; k++) {
        const ComposePiece* p = &res.pieces[k];
        if (p->op != COMPOSE_OP_TRANSLATE || (p->flags & COMPOSE_PIECE_SEAM_MIRROR) != 0) return false;
        if (p->panel == COMPOSE_PANEL_GROUP) {
            if ((p->flags & (COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS)) != 0) return false;
            if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
            if (grpMask == 0u) {
                grpMask = p->alpha;
                grpClip[0] = p->clipRect.x0; grpClip[1] = p->clipRect.y0;
                grpClip[2] = p->clipRect.x1; grpClip[3] = p->clipRect.y1;
            } else if (grpMask == p->alpha && grpClip[0] == p->clipRect.x0 && grpClip[2] == p->clipRect.x1 &&
                       p->clipRect.y0 <= grpClip[3] && p->clipRect.y1 >= grpClip[1]) {
                if (p->clipRect.y0 < grpClip[1]) grpClip[1] = p->clipRect.y0;
                if (p->clipRect.y1 > grpClip[3]) grpClip[3] = p->clipRect.y1;
            } else {
                return false;
            }
            continue;
        }
        allGroup = false;
        if (p->panel >= COMPOSE_PANELS) return false;
        if (!(p->dx >= -32768.0f && p->dx <= 32767.0f && p->dy >= -32768.0f && p->dy <= 32767.0f)) return false;
        // Guard dpWide panel-wide clips on Top screen (e.g. the plus bomb's horizontal blast sprite).
        if (p->panel == COMPOSE_PANEL_TOP && (p->clipRect.x0 < 40 || p->clipRect.x1 > 360)) return false;
        if ((p->flags & COMPOSE_PIECE_REPEAT) != 0) {
            if ((p->flags & (COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS)) != 0) return false;
            anyRepeat = true;
        }
    }

    // Case 2: pure COMPOSE_PANEL_GROUP fallback.
    if (allGroup) {
        if (grpMask == 0u) {
            Compose_commit(&m->cls, f, &res);
            CtrNeonX_clearUtkRun();
            return true;
        }
        if ((CtrNeonX_mask & NH_DEFER_GROUP) != 0) {
            uint32_t gcnt = f->groupCount < COMPOSE_MAX_GROUP ? f->groupCount : COMPOSE_MAX_GROUP;
            for (uint32_t gi = 0; gi < gcnt; gi++) {
                if ((f->groupChannel[gi] & grpMask) == 0u) continue;
                const ComposePiece* gp = &f->group[gi];
                if (gp->alpha == 0u) continue;
                if (gp->panel >= COMPOSE_PANELS || gp->op != COMPOSE_OP_TRANSLATE) return false;
                if ((float) (int16_t) gp->dx != gp->dx || (float) (int16_t) gp->dy != gp->dy) return false;
                if (gp->panel == COMPOSE_PANEL_TOP && (gp->clipRect.x0 < 40 || gp->clipRect.x1 > 360)) return false;
            }
            uint32_t gr = nhBeginOrExtendGroup(nx, m, grpMask, grpClip, bL, bT, bR, bB, hasEnv, 1u, 0u, 0u, nullptr);
            if (gr == 0u) return false;
            if (gr == 1u) {
                uint32_t ci = nx->cmdN++;
                NxCmd* c = &nx->cmds[ci];
                c->op = NX_OP_SPRITE;
                c->mask = 0x40u; c->customIdx = 0u;
                c->flags = flags;
                c->tpag = tpag; c->color = color;
                c->a = x; c->b = y; c->c = ox; c->d = oy; c->e = xs; c->f = ys; c->g = ang; c->h = alpha;
                nxBucketPush(nx, ci, c->op, c->mask, 0u);
            }
            Compose_commit(&m->cls, f, &res);
            if (res.landed != 0) m0bTcLand(&ds);
            CtrNeonX_clearUtkRun();
            return true;
        }
        return false;
    }
    if (grpMask != 0u) return false; // mixed dynamic group + panel piece -> leave to prevTc

    // Case 3: COMPOSE_PIECE_REPEAT (kills all 6,223 plus-bomb explosion syncs & 22 G81 holds!).
    const TexturePageItem* tp = nullptr;
    float sprY0 = 0.0f, sprY1 = 0.0f, callRows[2] = { 0.0f, 0.0f };
    uint32_t needAux = 0u;
    ComposeRepeatCopy repCopies[COMPOSE_MAX_PIECES][COMPOSE_REPEAT_MOST];
    uint32_t repN[COMPOSE_MAX_PIECES] = { 0 };
    if (anyRepeat) {
        // This route converts a whole sprite to parts; an arrow's stock repeat swaps at the whole-sprite terminal.
        if (nx->sharpPass == NX_KEEP_ART) return false;
        if (ang != 0.0f || !(ys > 0.0f) || r->dataWin == nullptr || (uint32_t) tpag >= r->dataWin->tpag.count) {
            return false;
        }
        tp = &r->dataWin->tpag.items[tpag];
        if (tp->targetWidth == 0 || tp->targetHeight == 0 ||
            tp->targetWidth != tp->sourceWidth || tp->targetHeight != tp->sourceHeight) {
            return false;
        }
        sprY0 = y + ((float) tp->targetY - oy) * ys;
        sprY1 = sprY0 + (float) tp->targetHeight * ys;
        callRows[0] = (sprY0 - f->viewY) * f->icy;
        callRows[1] = (sprY1 - f->viewY) * f->icy;
        for (uint32_t k = 0; k < cnt; k++) {
            const ComposePiece* p = &res.pieces[k];
            if ((p->flags & COMPOSE_PIECE_REPEAT) == 0 || p->alpha == 0u) continue;
            uint32_t rn = Compose_repeatCopies(f, p, callRows, repCopies[k]);
            if (rn > COMPOSE_REPEAT_MOST) return false;
            for (uint32_t ri = 0; ri < rn; ri++) {
                float cdy = repCopies[k][ri].dy;
                if (!(cdy >= -4096.0f && cdy <= 4096.0f) || cdy != (float) (int32_t) cdy) return false;
            }
            repN[k] = rn;
            needAux += rn * 8u;
        }
    }

    // A chain (resolveTwo's `dynamic` answer: G48's zap draws up to COMPOSE_MAX_PIECES copies of one sprite) records each
    // panel's run of copies under one clip and alpha as one plain batch (nhPushChainRun): one camera and one command in
    // place of one per copy. Only inside this one draw, in its order, so no batch spans a layering, clip, fade, state or
    // texture change; every other answer, and a draw with no such run, records as before.
    bool chainRuns = !anyRepeat && res.dynamic != 0 && cnt > 1u && nhHasChainRun(res.pieces, cnt);
    if (chainRuns) needAux = 2u * cnt;
    nhEnsureNotGroup(nx, m);
    if (nx->cmdN + cnt + NX_SHARP_RESERVE(nx) > NX_MAX_CMDS || nx->auxN + needAux > NX_MAX_AUX ||
        nx->customSetN + cnt > NX_MAX_CUSTOM_SET || nx->extraCamN + cnt > NX_MAX_EXTRA_CAMS) {
        if (nx->sharpPass != 0u) return false;
        nxFlushNow(nx, false, 0);
        if (cnt > NX_MAX_CMDS || needAux > NX_MAX_AUX || cnt > NX_MAX_CUSTOM_SET || cnt > NX_MAX_EXTRA_CAMS) {
            return false;
        }
    }
    const bool joins = f->entryRows && nxStripJoins(f, co); // (nxStripJoinAt)
    if (chainRuns) {
        for (uint32_t pnl = 0; pnl < COMPOSE_PANELS; pnl++) {
            uint8_t run[COMPOSE_MAX_PIECES];
            uint32_t n = 0u;
            for (uint32_t k = 0; k <= cnt; k++) {
                const ComposePiece* p = k < cnt ? &res.pieces[k] : nullptr;
                if (p != nullptr && !nhPieceOn(p, pnl)) continue;
                if (n != 0u && (p == nullptr || !nhSameRun(&res.pieces[run[0]], p))) {
                    if (!nhPushChainRun(nx, f, res.pieces, run, n, tpag, x, y, ox, oy, xs, ys, ang, color, alpha, flags))
                        return false;
                    n = 0u;
                }
                if (p != nullptr) run[n++] = (uint8_t) k;
            }
        }
        goto recorded;
    }
    for (uint32_t k = 0; k < cnt; k++) {
        const ComposePiece* p = &res.pieces[k];
        if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
        float ea = p->alpha == 255u ? alpha : alpha * ((float) p->alpha * (1.0f / 255.0f));
        float idxf = floorf(p->dx);
        if (idxf < -32768.0f || idxf > 32767.0f) return false;
        float fracX = (p->dx - idxf) * f->cx;

        if ((p->flags & COMPOSE_PIECE_REPEAT) != 0) {
            uint32_t rn = repN[k];
            if (rn == 0u) continue;
            TwoCamCamera cam;
            cam.on = 1u;
            cam.panel = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
            cam.dx = (int16_t) idxf;
            cam.dy = 0;
            cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
            cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
            const uint32_t ji = joins ? nxStripJoinAt(nx, &cam, tpag, color, ea, rn, xs, ys) : UINT32_MAX;
            uint8_t tg = ji != UINT32_MAX ? 0x80u : nxAddCustomSet(nx, &cam, 1u);
            if (tg == 0u) return false;
            uint32_t ao = nx->auxN;
            uint32_t wrote = 0u;
            float sxBase = 0.0f;
            float swBase = (float) tp->sourceWidth;
            float dstX = x + fracX + ((float) tp->targetX - ox) * xs;
            float invYs = 1.0f / ys;
            for (uint32_t ri = 0; ri < rn; ri++) {
                const ComposeRepeatCopy* rc = &repCopies[k][ri];
                int32_t cdy = (int32_t) rc->dy;
                int32_t r0 = (int32_t) rc->pc0;
                int32_t r1 = (int32_t) rc->pc1;
                int32_t cl0 = (int32_t) p->clipRect.y0 - cdy;
                int32_t cl1 = (int32_t) p->clipRect.y1 - cdy;
                if (r0 < cl0) r0 = cl0;
                if (r1 > cl1) r1 = cl1;
                if (r0 >= r1) continue;
                float ry0 = f->viewY + (float) r0 * f->cy;
                float ry1 = f->viewY + (float) r1 * f->cy;
                if (ry0 < sprY0) ry0 = sprY0;
                if (ry1 > sprY1) ry1 = sprY1;
                if (!(ry1 > ry0)) continue;
                float sy = (ry0 - sprY0) * invYs;
                float sh = (ry1 - ry0) * invYs;
                float* dst = &nx->aux[ao + wrote * 8u];
                dst[0] = sxBase; dst[1] = sy; dst[2] = swBase; dst[3] = sh;
                dst[4] = dstX;   dst[5] = ry0 + (float) cdy * f->cy;
                dst[6] = xs;     dst[7] = ys;
                wrote++;
            }
            if (wrote > 0u && ji != UINT32_MAX) {
                nx->auxN = ao + wrote * 8u;
                nx->cmds[ji].u1 += wrote; // (its copies end at ao: nxStripJoinAt)
            } else if (wrote > 0u) {
                nx->auxN = ao + wrote * 8u;
                uint32_t ci = nx->cmdN++;
                NxCmd* c = &nx->cmds[ci];
                c->op = NX_OP_STRIPS;
                nxPushMask(c, tg);
                c->flags = joins ? 1u | NX_STRIPS_REACT : 1u; // copies of a REPEAT piece are disjoint in panel Y
                c->tpag = tpag; c->color = color; c->u0 = ao; c->u1 = wrote; c->h = ea;
                nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            }
        } else if (!nhPushPieceSprite(nx, f, p, tpag, x, y, ox, oy, xs, ys, ang, color, ea, flags)) {
            return false;
        }
    }
recorded:
    Compose_commit(&m->cls, f, &res); if (res.dynamic && res.chainCut != 0) m->chainCutAt = m->chainCut != 0 ? m->chainCutAt : r->runner->frameCount, m->chainCut += res.chainCut; // M0B_CHAIN_CUT, as ctr_m0b.inc's resolve sites (one line: no line moves)
    if (res.landed != 0) m0bTcLand(&ds);
    CtrNeonX_clearUtkRun();
    return true;
}

// A sprite's group run (0xFB), over its box: nhPrepGroup's answer, 0 refused before any credit.
static NX_M0B_COLD uint32_t nhSpriteGroup(NxState* nx, M0b* m, Renderer* r, NxFadeSplit* fsplit, int32_t tpag, float x,
                                          float y, float ox, float oy, float xs, float ys, float ang) {
    float bL = x, bT = y, bR = x, bB = y;
    bool exactBox = false;
    bool hasEnv = nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, ang, &bL, &bT, &bR, &bB, &exactBox);
    return nhPrepGroup(nx, m, fsplit, bL, bT, bR, bB, hasEnv, 0u, 0u);
}

// Cold tail of nxDrawSprite past its credit (fadeSplit, group-target run (gr: its admission's answer), coverFill): it
// records, never refuses. Room for every copy was made before the admission (nxRoomFor); a SOUL's draw (soul !=
// nullptr) takes no split or run and gets goDrawSprite's latch after its command. flags: every copy's (NX_OP_SPRITE's).
// Extracting this shrinks nxDrawSprite in .text.hot.neonx from 5,664 B -> ~900 B (frees ~4.7 KB L1I!).
NX_M0B_INL void nhDrawSpriteColdT(NxState* nx, M0b* m, Renderer* r, uint8_t tag, uint32_t gr,
                                  float alphaMul, NxFadeSplit* fsplit, int32_t tpag, float x, float y, float ox,
                                  float oy, float xs, float ys, float ang, uint8_t flags, uint32_t color, float alpha,
                                  const Instance* soul, const bool rb) {
    bool arm = NX_RB_ARMED(rb, nx);
    if (tag == 0xFBu) {
        if (gr == 1u) {
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_SPRITE;
            c->mask = 0x40u; c->customIdx = 0u;
            c->flags = flags;
            c->tpag = tpag; c->color = color;
            c->a = x; c->b = y; c->c = ox; c->d = oy; c->e = xs; c->f = ys; c->g = ang; c->h = alpha;
            nxBucketPush(nx, ci, c->op, c->mask, 0u);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        for (uint32_t k = 0; k < fsplit->count; k++) {
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_SPRITE;
            nxPushMask(c, fsplit->tag[k]);
            c->flags = flags;
            c->tpag = tpag; c->color = color;
            c->a = x; c->b = y; c->c = ox; c->d = oy; c->e = xs; c->f = ys; c->g = ang;
            c->h = alpha * fsplit->mul[k];
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        if (arm) {
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            cl->op = NX_OP_SPRITE;
            cl->mask = 0u; cl->customIdx = 0u;
            cl->flags = flags;
            cl->tpag = tpag; cl->color = color;
            cl->a = x; cl->b = y; cl->c = ox; cl->d = oy; cl->e = xs; cl->f = ys; cl->g = ang; cl->h = alpha;
        }
        CtrNeonX_clearUtkRun();
        return;
    }
    if (tag == 0xFFu) {
        if (arm) {
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            cl->op = NX_OP_SPRITE;
            cl->mask = 0u; cl->customIdx = 0u;
            cl->flags = flags;
            cl->tpag = tpag; cl->color = color;
            cl->a = x; cl->b = y; cl->c = ox; cl->d = oy; cl->e = xs; cl->f = ys; cl->g = ang; cl->h = alpha;
        }
        CtrNeonX_clearUtkRun();
        return;
    }
    nhEnsureNotGroup(nx, m);
    if (tag == 0xFCu) {
        for (uint32_t k = 0; k < fsplit->count; k++) {
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_SPRITE;
            nxPushMask(c, fsplit->tag[k]);
            c->flags = flags;
            c->tpag = tpag; c->color = color;
            c->a = x; c->b = y; c->c = ox; c->d = oy; c->e = xs; c->f = ys; c->g = ang;
            c->h = alpha * fsplit->mul[k];
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        if (arm) {
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            cl->op = NX_OP_SPRITE;
            cl->mask = 0u; cl->customIdx = 0u;
            cl->flags = flags;
            cl->tpag = tpag; cl->color = color;
            cl->a = x; cl->b = y; cl->c = ox; cl->d = oy; cl->e = xs; cl->f = ys; cl->g = ang; cl->h = alpha;
        }
        CtrNeonX_clearUtkRun();
        return;
    }
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_SPRITE;
    nxPushMask(c, tag);
    c->flags = flags;
    c->tpag = tpag; c->color = color;
    c->a = x; c->b = y; c->c = ox; c->d = oy; c->e = xs; c->f = ys; c->g = ang; c->h = alpha * alphaMul;
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    if (soul != nullptr) CtrGameover_soulSeen(r, soul, x, y, c->h);
    if (arm && alphaMul != 1.0f) {
        nxMarkLogicalSkip(nx, ci);
        uint32_t li = nx->cmdN++;
        NxCmd* cl = &nx->cmds[li];
        *cl = *c;
        cl->mask = 0u; cl->customIdx = 0u; cl->h = alpha;
    }
    CtrNeonX_clearUtkRun();
}
static NX_M0B_COLD void nhDrawSpriteCold(NxState* nx, M0b* m, Renderer* r, uint8_t tag, uint32_t gr,
                                         float alphaMul, NxFadeSplit* fsplit, int32_t tpag, float x, float y, float ox,
                                         float oy, float xs, float ys, float ang, uint8_t flags, uint32_t color,
                                         float alpha, const Instance* soul) {
    nhDrawSpriteColdT(nx, m, r, tag, gr, alphaMul, fsplit, tpag, x, y, ox, oy, xs, ys, ang, flags, color, alpha, soul,
                      true);
}
static NX_M0B_COLD void nhDrawSpriteColdPlain(NxState* nx, M0b* m, Renderer* r, uint8_t tag, uint32_t gr,
                                              float alphaMul, NxFadeSplit* fsplit, int32_t tpag, float x, float y,
                                              float ox, float oy, float xs, float ys, float ang, uint8_t flags,
                                              uint32_t color, float alpha, const Instance* soul) {
    nhDrawSpriteColdT(nx, m, r, tag, gr, alphaMul, fsplit, tpag, x, y, ox, oy, xs, ys, ang, flags, color, alpha, soul,
                      false);
}

// An excursion-tracked owner's draw is the cameras' own: its ask reads the excursion operand, which notes and marks
// once a draw (m0bExcBefore/After). Any sited owner while excursions are on counts (a superset of m0bTcExcursion's).
NX_M0B_INL bool nxExcOwned(M0b* m, const Instance* own) {
    if (__builtin_expect(!m->excOn, 1) || m0bLingerNow != nullptr || own == nullptr || own->objectIndex < 0 ||
        own->objectIndex >= COMPOSE_MAX_OBJECTS)
        return false;
    uint32_t oi = (uint32_t) own->objectIndex;
    return (m->sited[oi / 32u] >> (oi % 32u) & 1u) != 0 || m0bTcExcTracked(m, m0bSiteOf(m, own));
}

// NH_R11_REACT, one ask a reaction draw. A sited sprite past the hot object
// rules (nxDrawSpriteT, about to call nxResolveSpriteMid) whose ask the specials can answer from the frame's facts skips
// TwoCam_askDraw. Known when, past this entry's own tests, nxResolveSpriteRule has no rule to evaluate (no current
// object or site rule; not excursion-tracked; the V3 learn refused by Compose_specRuleEx for an entry site, leaving
// only t->lastSite, which the ask's site writes again), and the specials decide TwoCamSpec_draw's answer:
// TwoCamSpec_reactPlace from the site (a reaction child's key in a frame with entry rows, the key's placement kept for
// the frame), then TwoCamSpec_reactAsk from the call's own operands (stay twin, excursion, the margin, the reaction's
// dy). The query is nxResolveSpriteAsk's (p1 sprite, exact box), the site TwoCam_askDraw's. Then, by the outcome:
//   a route (a table placement's, or DYNAMIC: the G81 blast's columns): the skipped ask's effects are made (the spec's
//     counters and answer into t->answer, t->lastSite, ruleMisses) and the draw goes to the routed take, resolved
//     there once (0xFE, NX_WHY_ROUTE); a table route's placement must not repeat once nor be a group run's
//     (nxResolveSlowEx's two tests, the second without its excursion term: refused either way);
//   a placement's own answer (the blast's row tiles): the spec's counters and answer are made into t->answer and
//     nxResolveSlowEx runs on that answer (NX_ASKED) from where TwoCam_askDraw returns, as without the switch.
// 0xFD: nothing changed, the cameras' ask follows. The site-only tests come first, so a draw that is not such a
// reaction's costs a few loads; NH_PROF and a G95 skull's interval ask as without the switch. The specials' frame
// cache keeps both successful placement facts and site-only refusals from the composer.
static NX_M0B_POST uint8_t nxReactAsk(NxState* nx, M0bTc* t, M0b* m, Renderer* r, bool sited, uint16_t obj, int32_t tpag, float x,
                                      float y, float ox, float oy, float xs, float ys, float ang, float alpha, float* alphaMul,
                                      NxFadeSplit* fs, uint32_t* outWhy) {
    if ((CtrAsr_spikeOff & NH_R11_REACT) != 0u) return 0xFDu;
    const uint32_t fm = CtrNeonX_mask;
    if (!sited || nx->prof != nullptr || (fm & NX_OBJ_PERSIST) == 0 || m->retireSkull || !nxReactObj(&m->frame, obj)) return 0xFDu;
#ifdef CTRPORT_ASG_ROLL
    if (ASG_EMBER_ON()) return 0xFDu;
#endif
    const ComposeSite cs = { obj, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, (int32_t) (int16_t) m0bSpriteOf(m, tpag) };
    uint32_t fact = 0;
    if (TwoCamSpec_reactPlace(&m->frame, &cs, &fact) != 0u) return 0xFDu;
    const uint32_t rgen = nxActiveRuleGen(nx);
    const uint32_t sk = m0bTcFastKey(m, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, tpag);
    const NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
    if (nx->objGen[obj] == rgen || (sr->gen == rgen && sr->obj == obj && sr->key == sk)) return 0xFDu;
    if ((fm & NH_EXC_FIX) != 0u && m->excOn && obj < COMPOSE_MAX_OBJECTS && m0bTcExcTracked(m, obj)) return 0xFDu;
    float b[4] = { x, y, x + 1.0f, y };
    bool exact = false;
    const bool env = ang == 0.0f && nhSpriteBox(r, tpag, x, y, ox, oy, xs, ys, 0.0f, &b[0], &b[1], &b[2], &b[3], &exact);
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = M0B_TC_G_SPRITE;
    q.g[0] = ox; q.g[1] = oy; q.g[2] = xs; q.g[3] = ys; q.g[4] = ang;
    float sprite[5] = { ox, oy, xs, ys, ang };
    if (env && exact) {
        q.p1 = sprite;
        M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, 0.0f, 0.0f, b[0], b[1], b[2], b[3]);
    }
    q.ahead = 2;
    TwoCamDrawSite s;
    memset(&s, 0, sizeof s);
    s.site.object = COMPOSE_NO_OBJECT;
    s.site.asset = -1;
    s.tpag = -1;
    const ComposeSite was = t->lastSite;
    m0bTcSite(&q, &s);
    // (the site the specials decided on, and the one the V3 learn hands Compose_specRuleEx, which refuses it)
    if (memcmp(&s.site, &cs, sizeof cs) != 0) return t->lastSite = was, 0xFDu;
    const uint32_t outcome = TwoCamSpec_reactAsk(&m->frame, &s, fact);
    if (outcome == 0u) return t->lastSite = was, 0xFDu;
    const uint32_t place = fact & 0xFFu;
    if (outcome == TWOCAMSPEC_REACT_TABLE_ROUTE) {
        if (nxPlaceRepeatsOnce(&m->frame, place)) return t->lastSite = was, 0xFDu;
        if ((fm & (NH_DEFER_GROUP | NH_RULE_V3B)) == (NH_DEFER_GROUP | NH_RULE_V3B) && fs != nullptr && q.excE == nullptr &&
            place < COMPOSE_MAX_PLACEMENTS && nx->placeMap[place].placeGen == nx->placeGen && nx->placeMap[place].kind == 6u)
            return t->lastSite = was, 0xFDu;
    }
    TwoCamSpec_reactCommit(&t->pair, fact, outcome, &t->answer);
    if (outcome == TWOCAMSPEC_REACT_ANSWER) { // (the rest of the ask: nxResolveSlowEx from TwoCam_askDraw's return)
        uint8_t unusedFill;
        return nxResolveSlowEx(nx, t, m, r, &q, NX_ALLOW_FADE | NX_ASKED, true, obj, &unusedFill, alphaMul, fs, outWhy, 0u);
    }
    if ((fm & NX_STAT_LOG) != 0) nx->stats.ruleMisses++; // (nxResolveSlowEx's, with its *outFade reset, alpha 1 and why)
    if (fs != nullptr) fs->count = 0;
    *alphaMul = 1.0f;
    *outWhy = NX_WHY_ROUTE;
    return 0xFEu;
}

// The sprite entry: room, admission (nxAdmitS), then the placement; a refusal at any step is nxSync and the cameras'
// own call with the draw as it came. Past the admission nothing refuses, so the credits below are the draw's one.
NX_M0B_INL void nxDrawSpriteT(Renderer* r, int32_t tpag, float x, float y, float ox, float oy,
                              float xs, float ys, float ang, uint32_t color, float alpha, const bool rb) {
    NxState* nx = nxState;
    if (__builtin_expect(!nx->inView || !nx->onApp || nx->inFlush, 0)) {
        if (nxStrikeBypass(nx, m0bState, r, nxOwner(r), COMPOSE_CALL_SPRITE, tpag, alpha) >= 0) nx->strikeRefused++;
        nx->prevTc.drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha); nxAfterSync(nx, r);
        return;
    }
    NxProf* prof = nx->prof;
    uint64_t pt0 = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;
    uint64_t pMiss0 = prof ? prof->fRecMiss : 0;
    uint64_t pSync0 = prof ? prof->fSync : 0;
    M0b* m = m0bState;
    M0bTc* t = m0bTc;
    const Instance* owner = nxOwner(r);
    int32_t item = __builtin_expect(m->battle.group == 20, 0) ? m0bNapstaDrawItem(m, r, tpag) : tpag;
    uint32_t why, detail = 0, grpRes = 0u;
    uint8_t spriteFlags = 0u; // NX_SPRITE_ART (an atlas battle button) or NX_SPRITE_KEEP_BOXEDGE (nxAdmitS)
    if (__builtin_expect(!nxRoomFor(nx, NX_ROOM_CMDS(rb, nx, 1u), 0, 0), 0)) { why = NX_WHY_CAP; goto sync; }
    const float inputAlpha = alpha; // The run key describes the producer; admission can change the recorded alpha.
    why = nxAdmitS(nx, r, owner, item, tpag, ox, oy, xs, ys, ang, &alpha, &detail, &spriteFlags, false);
    // A bone piece's sprite (NX_TERM_BONE_SNAP) is recorded with its owner's place, as one copy at one place: no fade
    // split or group run (each refused here, before any credit, or answered without one), room for its place.
    bool snap = why == NX_WHY_OWNER && detail == NX_TERM_BONE_SNAP;
    if (__builtin_expect(snap, 0)) {
        if (nx->grpOpen != 0u) goto sync;
        if (!nxRoomFor(nx, NX_ROOM_CMDS(rb, nx, 1u), 4u, 0u)) { why = NX_WHY_CAP; goto sync; }
        why = NX_ADMIT;
    }
    if (__builtin_expect(why != NX_ADMIT, 0)) goto sync;
    float alphaMul = 1.0f;
    // A SOUL's draw takes no fade split or group run (its latch is one place, one alpha): no split to hand back.
    bool soleCopy = detail == NX_TERM_HEART_SEEN || snap;
    NxFadeSplit fsplit;
    fsplit.count = 0;
    fsplit.grpMask = 0;
    NxFadeSplit* fs = soleCopy ? nullptr : &fsplit;
    uint8_t tag;
    if (__builtin_expect(t->pair.drawHookOn == 0, 0)) {
        tag = nx->allMask;
    } else {
        if (__builtin_expect(nxExcOwned(m, owner), 0)) { why = NX_WHY_EXC; goto sync; }
        const VMContext* vm = r->runner->vmContext;
        uint16_t obj = 0;
        bool sited = (owner != nullptr && vm->currentEventType == EVENT_DRAW &&
                      vm->currentEventSubtype != 64 && vm->currentEventSubtype != 74 && vm->currentEventSubtype != 75 &&
                      m0bTcFastObj(m, vm, owner, &obj) && obj < NX_MAX_OBJS);
        uint32_t rgen = nxActiveRuleGen(nx);
        if (__builtin_expect(sited && (CtrNeonX_mask & NX_OBJ_PERSIST) != 0 && nx->objGen[obj] == rgen, 1)) {
            const NxObjRule* rule = &nx->objRule[obj];
            uint8_t k = rule->kind;
            if (__builtin_expect(k == NX_OR_PLACE && (rule->flags & 3u) == 0u, 1)) {
                uint8_t pt = nhLookupPlace(nx, t, rule->place0, &alphaMul, fs);
                if (__builtin_expect(pt != 0xFDu, 1)) { tag = pt; goto got_tag; }
            } else if (__builtin_expect(k == NX_OR_FIXED, 1)) {
                nxMarkSeen(t, rule->place0, 1u);
                if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.ruleHits++;
                tag = rule->mask0;
                goto got_tag;
#ifdef CTRPORT_ASG_ROLL
            } else if (__builtin_expect(k == NX_OR_ASG_EMBER && (CtrAsr_spikeOff & NH_R8_REC_FAST) == 0u && ASG_EMBER_ON(), 0)) {
                const TwoCamCamera* col = nullptr;
                uint32_t asgWay = CtrAsgEmber_nxWay(r, item, y, ox, oy, xs, ys, &col);
                if (__builtin_expect(asgWay == ASG_NX_TAKE, 1)) {
                    uint8_t ctag = nhAsgEmberColTag(nx, col);
                    if (ctag == 0u) { why = NX_WHY_CAP; goto sync; }
                    if ((CtrNeonX_mask & NX_STAT_LOG) != 0) nx->stats.customCmds++;
                    CtrAsgEmber_nxCount(asgWay);
                    tag = ctag;
                    goto got_tag;
                }
#endif
            }
        }
        tag = nxResolveSpriteMid(nx, t, m, r, owner, sited, obj, item, x, y, ox, oy, xs, ys, ang, alpha,
                                 &alphaMul, fs, &why);
        if (__builtin_expect(tag == NX_TAG_NATIVE_STRIKE, 0)) {
            const uint8_t place = (uint8_t) why;
            tag = nhLookupPlace(nx, t, place, &alphaMul, fs);
            if (tag == 0xfdu) { why = NX_WHY_ROUTE; goto sync; }
            if (nxStrikeDraw(r, owner, alpha)) {
                if (tag < NX_TAG_NATIVE_STRIKE)
                    nxStrikeSprite(nx, m, r, owner, item, x, y, ox, oy, xs, ys, ang, color, alpha, place);
                else if (tag == 0xfcu) nx->strikeRefused++;
            }
        }
        if (__builtin_expect(tag == 0xFEu, 0)) goto sync;
    }

got_tag:
    if (__builtin_expect(tag >= 0xFBu || nx->grpOpen != 0u || (NX_RB_ARMED(rb, nx) && alphaMul != 1.0f), 0)) {
        // (a group run is admitted before the draw counts: refused, it is the cameras' own draw, nothing credited)
        if (tag == 0xFBu && (grpRes = nhSpriteGroup(nx, m, r, &fsplit, item, x, y, ox, oy, xs, ys, ang)) == 0u) {
            why = NX_WHY_FADE;
            goto sync;
        }
        if (tag == 0xfbu && nxStrikeBypass(nx, m, r, owner, COMPOSE_CALL_SPRITE, item, alpha) >= 0) nx->strikeRefused++;
        t->seq++;
        t->n.draws++;
        (rb ? nhDrawSpriteCold : nhDrawSpriteColdPlain)(nx, m, r, tag, grpRes, alphaMul, &fsplit, item, x, y, ox, oy,
                                                         xs, ys, ang,
                                                         (uint8_t) ((ang != 0.0f) ? NX_SPRITE_ROTATED : spriteFlags),
                                                         color, alpha, detail == NX_TERM_HEART_SEEN ? owner : nullptr);
        goto prof_done;
    }
    t->seq++;
    t->n.draws++;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_SPRITE;
    nxPushMask(c, tag);
    c->flags = (uint8_t) ((ang != 0.0f) ? NX_SPRITE_ROTATED : spriteFlags);
    c->tpag = item; c->color = color;
    c->a = x; c->b = y; c->c = ox; c->d = oy; c->e = xs; c->f = ys; c->g = ang; c->h = alpha * alphaMul;
    if (__builtin_expect(snap, 0)) { // (the owner's place, read once here: the replay moves it on each panel's grid)
        c->op = NX_OP_SPRITE_SNAP;
        c->flags |= (uint8_t) (CtrNeonX_boneAxes(owner) << 1);
        c->u0 = nx->auxN;
        nx->aux[nx->auxN++] = owner->x;
        nx->aux[nx->auxN++] = owner->y;
        nx->aux[nx->auxN++] = ys;
        nx->aux[nx->auxN++] = ang;
    }
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    // A SOUL's draw: goDrawSprite's latch now, with the live owner (its replay reaches it with none, and latches nothing)
    if (__builtin_expect(detail == NX_TERM_HEART_SEEN, 0)) CtrGameover_soulSeen(r, owner, x, y, c->h);
    if (__builtin_expect(*nx->utkState != 0u, 0)) {
        if (alphaMul < 0.9999f || snap) {
            CtrNeonX_clearUtkRun();
        } else {
            CtrNeonX_latchUtkRun(r, item, x, y, ox, oy, xs, ys, ang, color, inputAlpha, (m->battle.group != 20));
        }
    }
prof_done:
    if (__builtin_expect(prof != nullptr, 0)) {
        uint64_t dt = svcGetSystemTick() - pt0;
        uint64_t subDt = (prof->fRecMiss - pMiss0) + (prof->fSync - pSync0);
        uint64_t hitDt = dt > subDt ? dt - subDt : 0;
        prof->sumRecHit += hitDt;
        prof->fRecHit += hitDt;
    }
    return;

sync:
    if (why == NX_WHY_OWNER && detail == NX_TERM_MAGIC_ART && nx->sharpPass == 0u && nhArtBegin(nx)) {
        const uint32_t from = nx->cmdN, gen = nx->sliceGen;
        (rb ? nxDrawSprite : nxDrawSpritePlain)(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
        nhArtEnd(nx, r, item, from, gen);
        return;
    }
    if (why == NX_WHY_OWNER && (detail == NX_TERM_MAGIC_KEEP || detail == NX_TERM_MAGIC_SNAP) &&
        nx->sharpPass == 0u && nhSharpBegin(nx, r, item)) {
        (rb ? nxDrawSprite : nxDrawSpritePlain)(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
        nhSharpEnd(nx);
        return;
    }
    if (why == NX_WHY_REPEAT && m->battle.group == 307 && detail == 0 && spriteFlags == 0u &&
#ifndef CTRPORT_M0B_T1
        !nxOmegaRepeatOff &&
#endif
        nxRecordOmegaRepeat(nx, t, m, r, item, x, y, ox, oy, xs, ys, ang, color, alpha)) {
        t->seq++;
        t->n.draws++;
        return;
    }
    // On BoxEdge's existing sync, drain Top before the intact stock Bottom call. All other bypasses only report.
    const int strikePlace = nxStrikeBypass(nx, m, r, owner, COMPOSE_CALL_SPRITE, item, alpha);
    if (strikePlace >= 0) {
        if (why == NX_WHY_HOOK && detail == NX_HOOK_BOXEDGE)
            nxStrikeSprite(nx, m, r, owner, item, x, y, ox, oy, xs, ys, ang, color, alpha, (uint32_t) strikePlace);
        else nx->strikeRefused++;
    }
    // NH_DEFER_ROUTE: a routed draw recorded whole from its resolved pieces (never a SOUL's: its latch is one place; nor
    // a button from smalltext's atlas, whose pieces replay as stock sprites).
    if (why == NX_WHY_ROUTE && detail != NX_TERM_HEART_SEEN && detail != NX_TERM_BONE_SNAP &&
        (spriteFlags & NX_SPRITE_ART) == 0u && !NX_RB_ARMED(rb, nx) &&
        nhTryDeferRoutedSprite(nx, t, m, r, item, x, y, ox, oy, xs, ys, ang, color, alpha,
                               (uint8_t) ((ang != 0.0f) ? NX_SPRITE_ROTATED : spriteFlags))) {
        t->seq++;
        t->n.draws++;
        return;
    }
    nx->admSlot = NX_SLOT_S;
    nxSync(nx, why, detail);
    CtrNeonX_clearUtkRun();
    uint64_t ps0 = prof ? svcGetSystemTick() : 0;
    nx->prevTc.drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
    NX_LOGICAL_MIRROR_RB(rb, nx, r, nx->inner->drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha));
    nxAfterSync(nx, r);
    if (prof) nhProfSyncNote(prof, r, 0u, svcGetSystemTick() - ps0);
}
static NX_M0B_COLD void nxDrawSprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy,
                                     float xs, float ys, float ang, uint32_t color, float alpha) {
    nxDrawSpriteT(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha, true);
}
static NX_M0B_CODE void nxDrawSpritePlain(Renderer* r, int32_t tpag, float x, float y, float ox, float oy,
                                          float xs, float ys, float ang, uint32_t color, float alpha) {
    nxDrawSpriteT(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha, false);
}

// Shared template emitter for non-sprite commands — out-of-line cuts ~10 KB from .text.hot.neonx! (A committed cull,
// 0xFF, reaches only the reader form, for its logical copy: every caller returns before it otherwise.)
NX_M0B_INL void nhEmitCopiesT(NxState* nx, const M0b* m, uint8_t tag, uint32_t grpRes,
                              const NxFadeSplit* fs, const NxCmd* tmpl, float baseAlpha, float alphaMul, const bool rb) {
    bool arm = NX_RB_ARMED(rb, nx);
    if (__builtin_expect(rb && tag == 0xFFu, 0)) {
        if (arm) {
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            *cl = *tmpl;
            cl->mask = 0u; cl->customIdx = 0u; cl->h = baseAlpha;
        }
        return;
    }
    if (__builtin_expect(tag == 0xFBu, 0)) {
        if (grpRes == 1u) {
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            *c = *tmpl;
            c->mask = 0x40u; c->customIdx = 0u; c->h = baseAlpha;
            nxBucketPush(nx, ci, c->op, c->mask, 0u);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        for (uint32_t k = 0; k < fs->count; k++) {
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            *c = *tmpl;
            nxPushMask(c, fs->tag[k]);
            c->h = baseAlpha * fs->mul[k];
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        if (arm) {
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            *cl = *tmpl;
            cl->mask = 0u; cl->customIdx = 0u; cl->h = baseAlpha;
        }
        return;
    }
    nhEnsureNotGroup(nx, m);
    if (__builtin_expect(tag == 0xFCu, 0)) {
        for (uint32_t k = 0; k < fs->count; k++) {
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            *c = *tmpl;
            nxPushMask(c, fs->tag[k]);
            c->h = baseAlpha * fs->mul[k];
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        if (arm) {
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            *cl = *tmpl;
            cl->mask = 0u; cl->customIdx = 0u; cl->h = baseAlpha;
        }
        return;
    }
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    *c = *tmpl;
    nxPushMask(c, tag);
    c->h = baseAlpha * alphaMul;
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    if (__builtin_expect(arm && alphaMul != 1.0f, 0)) {
        nxMarkLogicalSkip(nx, ci);
        uint32_t li = nx->cmdN++;
        NxCmd* cl = &nx->cmds[li];
        *cl = *tmpl;
        cl->mask = 0u; cl->customIdx = 0u; cl->h = baseAlpha;
    }
}
static NX_M0B_COLD void nhEmitCopies(NxState* nx, const M0b* m, uint8_t tag, uint32_t grpRes,
                                     const NxFadeSplit* fs, const NxCmd* tmpl, float baseAlpha, float alphaMul) {
    nhEmitCopiesT(nx, m, tag, grpRes, fs, tmpl, baseAlpha, alphaMul, true);
}
static NX_M0B_CODE void nhEmitCopiesPlain(NxState* nx, const M0b* m, uint8_t tag, uint32_t grpRes,
                                          const NxFadeSplit* fs, const NxCmd* tmpl, float baseAlpha, float alphaMul) {
    nhEmitCopiesT(nx, m, tag, grpRes, fs, tmpl, baseAlpha, alphaMul, false);
}

// The recorded entries other than the sprite share its steps: room for the draw's copies (needRoom, NX_ROOM_CMDS: one
// copy a camera or the group run's, and a reader frame's logical copy), the slot's admission (nxAdmitSlot; NX_SLOTS
// for an entry with no hooks of its own), then the placement (nhResolveOther with the stock entry's query q; cache:
// its rule cache may answer). The tag to record under; 0xFD outside the recorded view (the cameras' entry as it
// stands); 0xFE with *why (and *detail) for nxSync and the cameras' own call, nothing credited. A group run (0xFB) is
// admitted here, before its credit (nhPrepGroup, over q's bounds: a box only when they are the ink's); *grpRes is its
// answer, its refusal 0xFE with NX_WHY_FADE, uncredited. NX_ADMIT_PLAIN_ONLY asks without a kept rule and declines a
// nonplain answer in the resolver, before the resolver credits or saves it. Only a vine may carry Magic to replay.
static NX_M0B_CODE uint8_t nxAdmitOther(NxState* nx, Renderer* r, uint32_t slot, M0bTcDraw* q, uint32_t allow, bool cache,
                                        uint32_t needRoom, uint32_t needAux, uint32_t needText, float* am, NxFadeSplit* fs,
                                        uint8_t* fill, uint32_t* grpRes, uint32_t* why, uint32_t* detail, uint32_t callBucket) {
    *detail = 0;
    *grpRes = 0u;
    *fill = 0u;
    *am = 1.0f;
    fs->count = 0;
    fs->grpMask = 0;
    if (!nx->inView || !nx->onApp || nx->inFlush) return 0xFDu;
    if (__builtin_expect(!nxRoomFor(nx, needRoom, needAux, needText), 0))
        return *why = NX_WHY_CAP, 0xFEu;
    nx->admSlot = (uint8_t) slot; // (NX_SLOTS: a rectangle, line, primitive or text)
    // Smalltext reads the live projection at layout, not a WORLD setter queued in this slice.
    if ((allow & NX_ALLOW_GLYPHS) != 0u && (!nx->initState.plainWorld || !nx->curState.plainWorld))
        return *why = NX_WHY_HOOK, 0xFEu;
    if (slot < NX_SLOTS) {
        *why = nxAdmitSlot(nx, r, slot, nxOwner(r), q->tpag, detail, (allow & NX_ALLOW_VINE_CRISP) != 0u);
        if (__builtin_expect(*why != NX_ADMIT, 0)) return 0xFEu;
    }
    M0b* m = m0bState;
    NxQBox qb;
    qb.done = 0;
    uint8_t tag = nhResolveOther(nx, m0bTc, m, r, q, &qb, allow | NX_ALLOW_FADE, cache, am, fs, fill, why, callBucket);
    if (__builtin_expect((allow & (NX_ALLOW_GLYPHS | NX_ADMIT_PLAIN_ONLY)) != 0u, 0)) return tag;
    // (a refused cover fill's detail, by call: 0 a part, 1 text, 2 an outline rectangle, 3 a primitive, 4 a coloured
    // rectangle, 6 a plain rectangle filling some of its cameras only (the one caller that takes a fill, not a mix))
    if (__builtin_expect(tag == 0xFEu && *why == NX_WHY_FILL, 0))
        *detail = nx->fillMixed ? 6u : q->call == COMPOSE_CALL_RECT && needAux != 0 ? 4u : q->call;
    if (__builtin_expect(tag == 0xFBu, 0)) {
        nhQBounds(q, &qb);
        *grpRes = nhPrepGroup(nx, m, fs, qb.b[0], qb.b[1], qb.b[2], qb.b[3], qb.kind == COMPOSE_BOUNDS_ACTUAL, needAux,
                              needText);
        if (*grpRes == 0u) return *why = NX_WHY_FADE, 0xFEu;
    }
    return tag;
}

// Whether the cameras make this draw themselves: outside the recorded view (0xFD, nothing pending to order against)
// or refused (0xFE: its reason counted and the work drained first, nxSync). The reason is read only for 0xFE. A
// committed cull (0xFF) is not theirs: the admission credited its place once and nobody draws it.
NX_M0B_INL bool nxCamerasDraw(NxState* nx, uint8_t tag, const uint32_t* why, const uint32_t* detail) {
    if (__builtin_expect(tag != 0xFDu && tag != 0xFEu, 1)) return false;
    if (tag == 0xFEu) nxSync(nx, *why, *detail);
    return true;
}

// Neon-H R8-R12: an upright reflect-extend part refused for its extend (NX_WHY_EXTEND, past the slot's admission) is
// recorded with its reflected copies (m0bRuleExtendPart) instead of synced: Asriel t14's rounded edge, 3,804 syncs.
static NX_M0B_COLD bool nhTryDeferExtendPart(NxState* nx, M0bTc* t, M0b* m, Renderer* r,
                                             int32_t tpag, float sx, float sy, float sw, float sh,
                                             float x, float y, float xs, float ys,
                                             uint32_t color, float alpha) {
    // (an armed reader frame's part entry never asks: its logical copy is the entry's)
    if ((CtrNeonX_mask & NH_DEFER_ROUTE) == 0u || !nx->curState.plainWorld ||
        m->frame.route != COMPOSE_ROUTE_COMPOSED || (m->frame.observersRuntime != 0 && nx->rbFrame == 0u)) {
        return false;
    }
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = M0B_TC_G_PART;
    q.g[0] = sx; q.g[1] = sy; q.g[2] = sw; q.g[3] = sh;
    q.g[4] = xs; q.g[5] = ys; q.g[6] = 0.0f;
    TwoCamDrawSite ds;
    memset(&ds, 0, sizeof(ds));
    m0bTcSite(&q, &ds);
    if (ds.site.object < NX_MAX_OBJS && m0bTcExcTracked(m, (uint16_t) ds.site.object)) return false;
    ComposeOperands op;
    if (!m0bTcOperands(&ds, &op) || q.excFault != 0) return false;
    const Instance* inst = (const Instance*) ds.instance;
    uint32_t instId = inst != nullptr ? (uint32_t) inst->instanceId : 0u;
    ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0u };
    ComposeResolved res;
    Compose_resolve(&m->frame, &ds.site, instId, &op, &target, &m->cls, t->seq, &res);
    uint32_t ext = res.resolver != 0xFFFFu ? Compose_caseExtend(m->frame.interval, res.resolver) : COMPOSE_EXTEND_NONE;
    if (res.status == COMPOSE_RESOLVED_INVALID_EXCURSION || res.status == COMPOSE_RESOLVED_PASS ||
        res.clears != 0 || res.source != COMPOSE_SOURCE_NONE || res.observers != 0 ||
        (res.writes & COMPOSE_WRITE_REFUSED) != 0 ||
        (ext != COMPOSE_EXTEND_REFLECT && ext != COMPOSE_EXTEND_NONE)) {
        return false;
    }
    const ComposeFrame* f = &m->frame;
    uint32_t cnt = res.count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res.count;
    const ComposeExtendPart basePart = { sx, sy, sw, sh, x, y, xs, ys };
    ComposeExtendPart copies[COMPOSE_MAX_PIECES][COMPOSE_EXTEND_REFLECT_MAX];
    uint32_t copyN[COMPOSE_MAX_PIECES] = { 0 };
    uint32_t needCmd = 0u, needAux = 0u, needCam = 0u;
    for (uint32_t k = 0; k < cnt; k++) {
        const ComposePiece* p = &res.pieces[k];
        if (p->panel >= COMPOSE_PANELS || p->op != COMPOSE_OP_TRANSLATE ||
            (p->flags & (COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_GATED)) != 0 ||
            (float) (int16_t) p->dx != p->dx || (float) (int16_t) p->dy != p->dy ||
            (p->panel == COMPOSE_PANEL_TOP && (p->clipRect.x0 < 40 || p->clipRect.x1 > 360))) {
            return false;
        }
        if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
        needCmd++; needAux += 6u; needCam++;
        uint32_t got = (ext == COMPOSE_EXTEND_REFLECT)
            ? m0bRuleExtendPart(COMPOSE_EXTEND_REFLECT, 0.0f, &basePart, p, f->viewY, f->cy, copies[k])
            : 0u;
        copyN[k] = got;
        if (got > 0u) { needCmd++; needAux += got * 8u; }
    }
    if (needCmd > 0u) {
        if (nx->cmdN + needCmd + NX_SHARP_RESERVE(nx) > NX_MAX_CMDS || nx->auxN + needAux > NX_MAX_AUX ||
            nx->customSetN + needCam > NX_MAX_CUSTOM_SET || nx->extraCamN + needCam > NX_MAX_EXTRA_CAMS) {
            return false;
        }
        nhEnsureNotGroup(nx, m);
        uint32_t bcN = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
        uint32_t svCmd = nx->cmdN, svAux = nx->auxN, svCs = nx->customSetN, svEc = nx->extraCamN;
        uint32_t svBkt[NX_BUCKETS_N];
        memcpy(svBkt, nx->bucketN, sizeof(svBkt));
        bool batchMir = (CtrNeonX_mask & NH_STRIP_BATCH) != 0;
        for (uint32_t k = 0; k < cnt; k++) {
            const ComposePiece* p = &res.pieces[k];
            if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
            TwoCamCamera cam = { 0 };
            cam.on = 1u;
            cam.panel = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
            cam.dx = (int16_t) p->dx; cam.dy = (int16_t) p->dy;
            cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
            cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
            uint8_t tg = 0u;
            for (uint32_t bi = 0; bi < bcN; bi++) {
                const TwoCamCamera* bc = &t->pair.cam[bi];
                if (bc->on && bc->panel == cam.panel && bc->dx == cam.dx && bc->dy == cam.dy &&
                    memcmp(bc->clip, cam.clip, sizeof(cam.clip)) == 0) {
                    tg = (uint8_t) (1u << bi); break;
                }
            }
            if (tg == 0u) tg = nxAddCustomSet(nx, &cam, 1u);
            if (tg == 0u) {
                nx->cmdN = svCmd; nx->auxN = svAux; nx->customSetN = svCs; nx->extraCamN = svEc;
                memcpy(nx->bucketN, svBkt, sizeof(svBkt));
                return false;
            }
            float ea = p->alpha == 255u ? alpha : alpha * ((float) p->alpha * (1.0f / 255.0f));
            uint32_t ao = nx->auxN;
            nx->aux[ao + 0] = sx; nx->aux[ao + 1] = sy; nx->aux[ao + 2] = sw;
            nx->aux[ao + 3] = sh; nx->aux[ao + 4] = 0.0f; nx->aux[ao + 5] = 0.0f;
            nx->auxN = ao + 6u;
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_SPRITE_PART; c->flags = 0u; c->tpag = tpag; c->color = color;
            nxPushMask(c, tg);
            c->a = x; c->b = y; c->c = xs; c->d = ys; c->e = 0.0f; c->u0 = ao; c->u1 = 0u; c->h = ea;
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            uint32_t got = copyN[k];
            if (got > 0u) {
                uint32_t rao = nx->auxN;
                uint8_t allValid = 1u;
                for (uint32_t ri = 0; ri < got; ri++) {
                    const ComposeExtendPart* e = &copies[k][ri];
                    float* dst = &nx->aux[rao + ri * 8u];
                    dst[0] = e->sx; dst[1] = e->sy; dst[2] = e->sw; dst[3] = e->sh;
                    dst[4] = e->x;  dst[5] = e->y;  dst[6] = e->xs; dst[7] = e->ys;
                    if (!(e->sw > 0.0f && e->sh > 0.0f && e->xs != 0.0f && e->ys != 0.0f)) allValid = 0u;
                }
                nx->auxN = rao + got * 8u;
                uint32_t rci = nx->cmdN++;
                NxCmd* rc = &nx->cmds[rci];
                rc->op = NX_OP_STRIPS; rc->flags = (batchMir && allValid) ? 2u : 0u;
                rc->tpag = tpag; rc->color = color;
                nxPushMask(rc, tg);
                rc->u0 = rao; rc->u1 = got; rc->h = ea;
                nxBucketPush(nx, rci, rc->op, rc->mask, rc->customIdx);
            }
        }
    }
    Compose_commit(&m->cls, f, &res);
    if (res.landed != 0) m0bTcLand(&ds);
    t->seq++; t->n.draws++;
    CtrNeonX_clearUtkRun();
    return true;
}

// Replay visits cameras inside a command. Multiple cameras on one panel would transpose tile and camera order.
static NX_M0B_COLD bool nhTileOrder(const NxState* nx, const NxPlaceMap* pm, uint8_t mask) {
    if (pm != nullptr && pm->kind == 2u) {
        uint32_t panels = 0;
        for (uint32_t i = 0; i < pm->custN; i++) {
            const TwoCamCamera* c = &pm->cust[i];
            if (!c->on) continue;
            uint32_t bit = c->panel == TWOCAM_PANEL_BOTTOM ? 2u : 1u;
            if (panels & bit) return false;
            panels |= bit;
        }
        return true;
    }
    uint32_t top = mask & nx->topMask, bottom = mask & nx->botMask;
    return (top & (top - 1u)) == 0u && (bottom & (bottom - 1u)) == 0u;
}

// Ordinary source-room encounter entry: coalesce contiguous unowned room tiles into one NX_OP_TILE_RUN command.
// Preserves exact draw order (interleaving with moving SOUL and foreground closes any open run automatically).
static NX_M0B_CODE bool nhTryTileRun(NxState* nx, Renderer* r, int32_t tpag,
                                     float sx, float sy, float sw, float sh,
                                     float x, float y, float xs, float ys, float ang,
                                     float px, float py, uint32_t color, float alpha) {
    if (__builtin_expect(nx->entryOn == 0u || CtrM0b_unowned != COMPOSE_UNOWNED_TILES, 1)) return false;
    if (!nx->inView || !nx->onApp || nx->inFlush || !nx->curState.plainWorld || nx->grpOpen != 0u) return false;
    if (ang != 0.0f || px != 0.0f || py != 0.0f || xs != 1.0f || ys != 1.0f) return false;
    int32_t isx = (int32_t) sx, isy = (int32_t) sy, isw = (int32_t) sw, ish = (int32_t) sh;
    if (isx < 0 || isy < 0 || isw <= 0 || ish <= 0 ||
        isx > 4095 || isy > 4095 || isw > 4095 || ish > 4095 ||
        (float) isx != sx || (float) isy != sy || (float) isw != sw || (float) ish != sh) return false;
    nx->entryStats.tileOpp++;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    // An open run can reuse a tile's answer, never an owned or retained draw's.
    if ((vm != nullptr && vm->currentInstance != nullptr) || m0bLingerNow != nullptr || m0bRetainNow != nullptr) {
        nx->tileRunOpen = 0u;
        nx->entryStats.tileFallScope++;
        return false;
    }
    M0bTc* t = m0bTc;
    if (__builtin_expect(nx->tileRunOpen != 0u &&
                         nx->cmdN == nx->tileRunCmdIdx + 1u &&
                         nx->tileRunSeq == t->seq &&
                         nx->tileRunSliceGen == nx->sliceGen &&
                         nx->tileRunTpag == tpag &&
                         nx->tileRunColor == color &&
                         nx->tileRunAlpha == alpha &&
                         nx->auxN + 4u <= NX_MAX_AUX, 1)) {
        uint32_t ao = nx->auxN;
        nx->aux[ao + 0u] = nxU32ToF((uint32_t) isx | ((uint32_t) isy << 16));
        nx->aux[ao + 1u] = nxU32ToF((uint32_t) isw | ((uint32_t) ish << 16));
        nx->aux[ao + 2u] = x;
        nx->aux[ao + 3u] = y;
        nx->auxN = ao + 4u;
        nx->cmds[nx->tileRunCmdIdx].u1++;
        t->seq++;
        t->n.draws++;
        nx->tileRunSeq = t->seq;
        if (nx->tileRunPlace < COMPOSE_MAX_PLACEMENTS) {
            nxMarkSeen(t, nx->tileRunPlace, 1u);
            if ((CtrNeonX_mask & NX_STAT_LOG) != 0) { nx->stats.ruleHits++; nx->stats.placeHits++; }
        }
        nx->entryStats.tileTiles++;
        return true;
    }
    nx->tileRunOpen = 0u;
    if (!nxRoomFor(nx, NX_ROOM_CMDS(true, nx, 1u), 4u, 0u)) { nx->entryStats.tileFallRoom++; return false; }
    uint32_t detail = 0u;
    nx->admSlot = NX_SLOT_P;
    if (nxAdmitSlot(nx, r, NX_SLOT_P, nullptr, tpag, &detail, false) != NX_ADMIT) {
        nx->entryStats.tileFallAdmit++;
        return false;
    }
    M0b* m = m0bState;
    uint8_t tag = 0xFEu;
    uint8_t place = 0xFFu;
    float am = 1.0f;
    if (t->pair.drawHookOn == 0) {
        tag = nx->allMask;
        if (!nhTileOrder(nx, nullptr, tag)) { nx->entryStats.tileFallScope++; return false; }
    } else {
        if (vm == nullptr || (CtrNeonX_mask & (NX_OBJ_PERSIST | NH_RULE_V3)) != (NX_OBJ_PERSIST | NH_RULE_V3) ||
            m->battle.group == 20 || m->frame.route != COMPOSE_ROUTE_COMPOSED || m->frame.observersRuntime != 0) {
            nx->entryStats.tileFallScope++;
            return false;
        }
        int32_t sub = vm->currentEventSubtype;
        uint8_t uev = (uint8_t) (vm->currentEventType != EVENT_DRAW ? COMPOSE_EVENT_OTHER
                                 : (sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW));
        uint32_t sk = m0bTcFastKey(m, uev, COMPOSE_CALL_SPRITE, tpag);
        const NxSiteRule* sr = &nx->siteRule[((uint32_t) COMPOSE_NO_OBJECT ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
        if (sr->gen != nx->topoGen || sr->obj != (uint16_t) COMPOSE_NO_OBJECT || sr->key != sk ||
            sr->kind != NX_OR_PLACE || (sr->flags & 3u) != 0u || sr->place0 >= COMPOSE_MAX_PLACEMENTS) {
            nx->entryStats.tileFallRule++;
            return false;
        }
        const NxPlaceMap* pm = &nx->placeMap[sr->place0];
        if (pm->placeGen != nx->placeGen || (pm->kind != 1u && pm->kind != 2u)) {
            nx->entryStats.tileFallRule++;
            return false;
        }
        if (!nhTileOrder(nx, pm, pm->mask)) { nx->entryStats.tileFallScope++; return false; }
        tag = nhLookupPlace(nx, t, sr->place0, &am, nullptr);
        if (tag >= 0xFBu) {
            nx->entryStats.tileFallRule++;
            return false;
        }
        place = sr->place0;
    }
    uint32_t ao = nx->auxN;
    nx->aux[ao + 0u] = nxU32ToF((uint32_t) isx | ((uint32_t) isy << 16));
    nx->aux[ao + 1u] = nxU32ToF((uint32_t) isw | ((uint32_t) ish << 16));
    nx->aux[ao + 2u] = x;
    nx->aux[ao + 3u] = y;
    nx->auxN = ao + 4u;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_TILE_RUN;
    nxPushMask(c, tag);
    c->flags = 0u;
    c->tpag = tpag;
    c->color = color;
    c->a = 0.0f; c->b = 0.0f; c->c = 1.0f; c->d = 1.0f; c->e = 0.0f;
    c->u0 = ao;
    c->u1 = 1u;
    c->h = alpha * am;
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    t->seq++;
    t->n.draws++;
    nx->tileRunCmdIdx = ci;
    nx->tileRunSeq = t->seq;
    nx->tileRunSliceGen = nx->sliceGen;
    nx->tileRunTpag = tpag;
    nx->tileRunColor = color;
    nx->tileRunAlpha = alpha;
    nx->tileRunPlace = place;
    nx->tileRunOpen = 1u;
    nx->entryStats.tileRuns++;
    nx->entryStats.tileTiles++;
    return true;
}

NX_M0B_INL void nxDrawSpritePartT(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                                  float x, float y, float xs, float ys, float ang, float px, float py,
                                  uint32_t color, float alpha, const bool rb) {
    NxState* nx = nxState;
    if (__builtin_expect(nx->entryOn != 0u, 0) &&
        nhTryTileRun(nx, r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha))
        return;
    uint32_t why, detail, grpRes;
    float box[4], am;
    uint8_t df;
    NxFadeSplit fs;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1); // (m0bTcDrawSpritePart's query)
    q.kind = M0B_TC_G_PART, q.copies = 1, q.g[0] = sx, q.g[1] = sy, q.g[2] = sw, q.g[3] = sh, q.g[4] = xs, q.g[5] = ys, q.g[6] = ang;
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOT_P, &q, 0u, true, NX_ROOM_CMDS(rb, nx, 1u),
                               NX_RB_CAPTURED(rb, nx) != 0u ? 8u : 6u, 0u, &am, &fs, &df,
                               &grpRes, &why, &detail, 1u);
    if (__builtin_expect(tag == 0xFEu, 0) && why == NX_WHY_OWNER && (detail == NX_TERM_MAGIC_KEEP || detail == NX_TERM_MAGIC_SNAP) &&
        nx->sharpPass == 0u && nhSharpBegin(nx, r, tpag)) {
        (rb ? nxDrawSpritePart : nxDrawSpritePartPlain)(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
        nhSharpEnd(nx);
        return;
    }
    // R18: bone piece drawSpritePart (NX_TERM_BONE_SNAP) deferred with owner's place as a single non-split copy.
    bool snap = (tag == 0xFEu && why == NX_WHY_OWNER && detail == NX_TERM_BONE_SNAP);
    const bool wasBoneSnap = snap;
    const Instance* snapOwner = nullptr;
    if (__builtin_expect(snap, 0)) {
        snapOwner = nxOwner(r);
        const GMLCamera* camera = r->runner != nullptr ? Runner_getCameraForView(r->runner, 0) : nullptr;
        const M0b* m = m0bState;
        if (snapOwner == nullptr || nx->grpOpen != 0u || !nx->curState.plainWorld ||
            camera == nullptr || camera->viewAngle != 0.0f || !(m->frame.cx > 0.0f && m->frame.cy > 0.0f) ||
            !m->composed || m0bMode != M0B_PLACED) {
            snap = false;
        } else if (!nxRoomFor(nx, NX_ROOM_CMDS(rb, nx, 1u), 12u, 0u)) {
            why = NX_WHY_CAP;
            snap = false;
        } else {
            // A drain retains the admitted entries. DrawPC reads the renderer's actual blend mode and enable,
            // not the recorded shadows: leave a call with unapplied blend state to the cameras.
            if (nx->initState.blendMode != nx->curState.blendMode ||
                nx->initState.blendEnable != nx->curState.blendEnable ||
                (nx->curState.blendMode == bm_complex && memcmp(&nx->initState.blendFactors, &nx->curState.blendFactors,
                                                               sizeof(BlendFactors)) != 0)) snap = false;
            // The native camera's part box includes source ink, grid and Smart decisions. A raw quad
            // cannot establish a resolver's row/stay guard or the two puts of a dual camera.
            if (snap && (m0bPartBox(box, r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, alpha) != COMPOSE_BOUNDS_ACTUAL ||
                         box[0] > box[2] || box[1] > box[3])) {
                why = NX_WHY_OWNER; detail = NX_TERM_BONE_SNAP;
                snap = false;
            }
            if (snap) {
                uint32_t rwhy = NX_WHY_OWNER;
                // (q's bounds are this box: its part box, ACTUAL, in a plain world: m0bTcBounds' own answer)
                NxQBox qb = { { box[0], box[1], box[2], box[3] }, COMPOSE_BOUNDS_ACTUAL, 1 };
                tag = nhResolveOther(nx, m0bTc, m0bState, r, &q, &qb, 0u, true, &am, nullptr, &df, &rwhy, 1u);
                if (tag == 0xFEu) {
                    why = rwhy; detail = 0;
                    snap = false;
                } else if (tag == 0xFBu || tag == 0xFCu || df != 0u) {
                    why = NX_WHY_OWNER; detail = NX_TERM_BONE_SNAP;
                    tag = 0xFEu;
                    snap = false;
                }
            }
        }
    }
    if (!wasBoneSnap && tag == 0xFEu && why == NX_WHY_EXTEND && ang == 0.0f && px == 0.0f && py == 0.0f &&
        !NX_RB_ARMED(rb, nx) &&
        nhTryDeferExtendPart(nx, m0bTc, m0bState, r, tpag, sx, sy, sw, sh, x, y, xs, ys, color, alpha))
        return;
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
        NX_LOGICAL_MIRROR_RB(rb, nx, r, nx->inner->drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color,
                                                                  alpha));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 1u, svcGetSystemTick() - ps0);
        return;
    }
    M0bTc* t = m0bTc; M0b* m = m0bState;
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && !NX_RB_ARMED(rb, nx)) return;
    // Unified NX_STRIPS_SURFACE coalescer for captured logical-prefix sprites (G52/G78 Heat, G47/G91 waves).
    if (__builtin_expect(NX_RB_CAPTURED(rb, nx) != 0u && ang == 0.0f && px == 0.0f && py == 0.0f &&
                         tag < 0xFBu && !snap && nx->grpOpen == 0u &&
                         !(NX_RB_ARMED(rb, nx) && am != 1.0f), 0)) {
        const NxCapturedSprite* cap = nxFindCapturedByTpag(nx, tpag);
        if (cap != nullptr && nx->auxN + 8u <= NX_MAX_AUX) {
            uint8_t wantMask = (tag & 0x80u) == 0u ? tag : 0x80u;
            uint8_t wantCustom = (tag & 0x80u) == 0u ? 0u : (uint8_t) (tag & 0x7Fu);
            float ea = alpha * am;
            if (nx->cmdN > 0u) {
                uint32_t pi = nx->cmdN - 1u;
                NxCmd* prev = &nx->cmds[pi];
                if (prev->op == NX_OP_STRIPS && prev->flags == NX_STRIPS_SURFACE &&
                    prev->tpag == tpag && prev->color == color && prev->h == ea &&
                    prev->mask == wantMask && prev->customIdx == wantCustom &&
                    prev->u0 + prev->u1 * 8u == nx->auxN && prev->u1 < 640u &&
                    !nxLogicalSkipIsSet(nx, pi)) {
                    float* dst = &nx->aux[nx->auxN];
                    dst[0] = sx; dst[1] = sy; dst[2] = sw; dst[3] = sh;
                    dst[4] = x;  dst[5] = y;  dst[6] = xs; dst[7] = ys;
                    nx->auxN += 8u;
                    prev->u1++;
                    nx->rbStripRows++;
                    return;
                }
            }
            uint32_t ao = nx->auxN;
            float* dst = &nx->aux[ao];
            dst[0] = sx; dst[1] = sy; dst[2] = sw; dst[3] = sh;
            dst[4] = x;  dst[5] = y;  dst[6] = xs; dst[7] = ys;
            nx->auxN = ao + 8u;
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_STRIPS;
            c->mask = wantMask; c->customIdx = wantCustom;
            c->flags = NX_STRIPS_SURFACE;
            c->tpag = tpag; c->color = color;
            c->a = nxI32ToF(cap->surfaceId);
            c->b = nxU32ToF(cap->version);
            c->c = 0.0f; c->d = 0.0f; c->e = 0.0f;
            c->u0 = ao; c->u1 = 1u; c->h = ea;
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            nx->rbStrips++;
            nx->rbStripRows++;
            return;
        }
    }
    uint32_t ao = nx->auxN;
    nx->aux[ao + 0] = sx; nx->aux[ao + 1] = sy; nx->aux[ao + 2] = sw;
    nx->aux[ao + 3] = sh; nx->aux[ao + 4] = px; nx->aux[ao + 5] = py;
    if (__builtin_expect(snap, 0)) {
        nx->aux[ao + 6] = snapOwner->x;
        nx->aux[ao + 7] = snapOwner->y;
        // The same ink division m0bTcInkOf uses, before bonepulse moves the piece on its selected target.
        const ComposeFrame* f = &m->frame;
        nx->aux[ao + 8] = (box[0] - f->viewX) / f->cx;
        nx->aux[ao + 9] = (box[1] - f->viewY) / f->cy;
        nx->aux[ao + 10] = (box[2] - f->viewX) / f->cx;
        nx->aux[ao + 11] = (box[3] - f->viewY) / f->cy;
        nx->auxN = ao + 12u;
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        c->op = NX_OP_PART_SNAP;
        if (rb && tag == 0xFFu) {
            c->mask = 0u; c->customIdx = 0u; c->h = alpha;
        } else {
            nxPushMask(c, tag);
            c->h = alpha * am;
        }
        c->flags = (uint8_t) (((ang != 0.0f) ? 1u : 0u) | (CtrNeonX_boneAxes(snapOwner) << 1));
        c->tpag = tpag; c->color = color;
        c->a = x; c->b = y; c->c = xs; c->d = ys; c->e = ang;
        c->u0 = ao; c->u1 = 0;
        if (!rb || tag != 0xFFu) nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
        if (NX_RB_ARMED(rb, nx) && tag != 0xFFu && am != 1.0f) {
            nxMarkLogicalSkip(nx, ci);
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            *cl = *c;
            cl->mask = 0u; cl->customIdx = 0u; cl->h = alpha;
        }
        return;
    }
    nx->auxN = ao + 6u;
    NxCmd tmpl;
    tmpl.op = NX_OP_SPRITE_PART; tmpl.flags = (ang != 0.0f) ? 1u : 0u;
    tmpl.tpag = tpag; tmpl.color = color;
    tmpl.a = x; tmpl.b = y; tmpl.c = xs; tmpl.d = ys; tmpl.e = ang; tmpl.u0 = ao; tmpl.u1 = 0;
    (rb ? nhEmitCopies : nhEmitCopiesPlain)(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}
static NX_M0B_COLD void nxDrawSpritePart(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                                         float x, float y, float xs, float ys, float ang, float px, float py,
                                         uint32_t color, float alpha) {
    nxDrawSpritePartT(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha, true);
}
static NX_M0B_COLD void nxDrawSpritePartPlain(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                                              float x, float y, float xs, float ys, float ang, float px, float py,
                                              uint32_t color, float alpha) {
    nxDrawSpritePartT(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha, false);
}
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)

// ---[ Omega's warned strike continued down the Bottom (ctr_m0b.inc's M0B_VINE) ]--------------------------------------
// The strike's draw (drawSprite's operands at scale 1) in a Neon-X frame: false, nothing asked or credited, where the
// sprite entry's own call must draw it whole: outside the recorded view (that entry's 0xFD, which mirrors nothing), a
// reader frame's logical image armed, a group run open, or a sprite slot the stock entry would not record as one plain
// sprite. Else one admission before any credit, as the part entry admits its own call (the parts' slot, NX_SLOT_P), with
// the room box of the whole projected span (`span`, ACTUAL: the stock columns and every part at k's length), so a cull
// is the whole picture's. Ask afresh and accept only the unchanged camera mask or a cull. Its answer:
//   - a camera mask: the stock sprite, as the sprite entry records it (NX_OP_SPRITE), for its Top cameras, and one
//     NX_OP_VINE_EXT (its cosine and sine in f and g, k in customIdx) for its Bottom ones, credited once;
//   - a committed cull (0xFF): credited once, nothing drawn;
//   - anything else, refused (0xFE), a group run, a fade's split or a camera set: the sprite entry's refusal, synced
//     (NX_SLOT_S), then the cameras' own whole stock sprite and its logical mirror, nothing credited.
// No fixed target's pass replays either copy: a group run's pass takes only its run's copies, and the logical image's
// only a frame armed for it.
// The parts' slot admitted for the frame's first strike stands for the rest of them (the sprite's own admission reads the
// pen and the dialogue live for each), while the frame, surface, object, entry and Magic's answer do.
typedef struct { const void* entry; const void* use; uint32_t frame; int32_t surf, obj; uint8_t crisp; } NxVineSlot; // use: the terminal it was admitted for
static NxVineSlot nxVineSlot __attribute__((section(".bss.neonx")));

// The strike's placement from the rule the stock entry keeps for its site (the same object, event, call and picture), with
// the strike's own box against that rule's stay and margin: the camera mask and alpha of a plain placement, as the ask
// answers (NX_ADMIT_PLAIN_ONLY), credited once; 0 (nothing credited) wherever anything else would be asked.
static NX_M0B_COLD uint8_t nxVineKept(NxState* nx, const Renderer* r, const Instance* owner, int32_t tpag,
                                      const float* span, float* am) {
    M0bTc* t = m0bTc;
    const M0b* m = m0bState;
    const VMContext* vm = r->runner->vmContext;
    const uint32_t mask = CtrNeonX_mask;
    uint16_t obj = 0;
    if (t->pair.drawHookOn == 0 || m->excOn || (mask & NX_OBJ_PERSIST) == 0u || (mask & (NH_RULE_V2 | NH_RULE_V3)) == 0u ||
        owner == nullptr || vm->currentEventType != EVENT_DRAW || vm->currentEventSubtype == 64 ||
        vm->currentEventSubtype == 74 || vm->currentEventSubtype == 75 || !m0bTcFastObj(m, vm, owner, &obj) || obj >= NX_MAX_OBJS)
        return 0u;
    uint32_t place, flags;
    if (nx->objGen[obj] == nx->topoGen && nx->objRule[obj].kind == NX_OR_PLACE) {
        place = nx->objRule[obj].place0, flags = nx->objRule[obj].flags;
    } else {
        const uint32_t sk = m0bTcFastKey(m, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, tpag);
        const NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
        if (sr->gen != nx->topoGen || sr->obj != obj || sr->key != sk || sr->kind != NX_OR_PLACE) return 0u;
        place = sr->place0, flags = sr->flags;
    }
    if (place >= COMPOSE_MAX_PLACEMENTS ||
        !nhStayMarginOk(&m->frame, (flags & 1u) != 0u, (flags & 2u) != 0u, span[0], span[1], span[2], span[3], true, true))
        return 0u;
    const NxPlaceMap* pm = &nx->placeMap[place];
    if (pm->placeGen != nx->placeGen || pm->kind != 1u || (pm->mask & nx->allMask) != pm->mask) return 0u;
    *am = pm->alphaMul;
    nxMarkSeen(t, (uint8_t) place, 1u);
    return pm->mask;
}

static NX_M0B_COLD bool nxDrawVine(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float ang, float cs,
                                   float sn, uint32_t color, float alpha, uint32_t k, const float* span, const bool rb) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush || NX_RB_ARMED(rb, nx) || nx->grpOpen != 0u ||
        nx->prevTc.drawSprite != NX_CAM_SPRITE)
        return false;
    const Instance* owner = nxOwner(r);
    uint32_t why, detail = 0u, grpRes;
    uint8_t spriteFlags = 0u;
    float sa = alpha;
    if (nxAdmitS(nx, r, owner, tpag, tpag, ox, oy, 1.0f, 1.0f, ang, &sa, &detail, &spriteFlags, true) != NX_ADMIT ||
        (detail != NX_TERM_OK && detail != NX_TERM_MAGIC_KEEP) || spriteFlags != 0u || sa != alpha)
        return false;
    const uint8_t crisp = detail == NX_TERM_MAGIC_KEEP ? NX_VINE_CRISP : 0u;
    const uint32_t allow = NX_ADMIT_PLAIN_ONLY | (crisp != 0u ? NX_ALLOW_VINE_CRISP : 0u);
    float am;
    uint8_t df;
    NxFadeSplit fs;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, 0.0f, 0.0f, span[0], span[1], span[2], span[3]);
    uint8_t tag = 0u;
    const NxTermFastCtx* tfc = nx->termFast;
    if (tfc != nullptr && nxRoomFor(nx, NX_ROOM_CMDS(rb, nx, 2u), 0u, 0u)) {
        NxVineSlot now = { (const void*) nx->inner->drawSpritePart, nullptr, *tfc->framePtr, *tfc->boundSurfPtr, owner->objectIndex, crisp };
        bool slot = nx->prevTc.drawSpritePart == m0bTcDrawSpritePart && nxVineSlot.entry == now.entry && nxVineSlot.frame == now.frame &&
                    nxVineSlot.surf == now.surf && nxVineSlot.obj == now.obj && nxVineSlot.crisp == now.crisp;
        if (slot) NX_TERM_USE(nx, p, (__typeof__(nx->term.p)) nxVineSlot.use);
        else {
            nx->admSlot = NX_SLOT_P;
            slot = nxAdmitSlot(nx, r, NX_SLOT_P, owner, tpag, &detail, crisp != 0u) == NX_ADMIT;
            if (slot) now.use = (const void*) nx->term.p, nxVineSlot = now;
        }
        if (slot) tag = nxVineKept(nx, r, owner, tpag, span, &am);
    }
    if (tag == 0u) {
        tag = nxAdmitOther(nx, r, NX_SLOT_P, &q, allow, false, NX_ROOM_CMDS(rb, nx, 2u), 0u, 0u, &am, &fs,
                           &df, &grpRes, &why, &detail, 1u);
        if (__builtin_expect(tag >= 0xFDu && tag != 0xFFu, 0)) { // (an ask alone refuses, and gives its reason)
            if (tag == 0xFDu) return false;
            if (nxStrikeBypass(nx, m0bState, r, owner, COMPOSE_CALL_SPRITE, tpag, alpha) >= 0) nx->strikeRefused++;
            nx->admSlot = NX_SLOT_S;
            nxSync(nx, why, detail);
            CtrNeonX_clearUtkRun();
            uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
            nx->prevTc.drawSprite(r, tpag, x, y, ox, oy, 1.0f, 1.0f, ang, color, alpha);
            NX_LOGICAL_MIRROR_RB(rb, nx, r, nx->inner->drawSprite(r, tpag, x, y, ox, oy, 1.0f, 1.0f, ang, color, alpha));
            nxAfterSync(nx, r);
            if (nx->prof) nhProfSyncNote(nx->prof, r, 0u, svcGetSystemTick() - ps0);
            return true;
        }
    }
    M0bTc* t = m0bTc;
    t->seq++;
    t->n.draws++;
    if (*nx->utkState != 0u) CtrNeonX_clearUtkRun();
    if (tag == 0xFFu) return true;
    const uint8_t bottom = tag & nx->botMask, top = tag & (uint8_t) ~nx->botMask;
    const float h = alpha * am;
    if (top != 0u) {
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        c->op = NX_OP_SPRITE;
        c->mask = top, c->customIdx = 0u;
        c->flags = crisp | (uint8_t) (ang != 0.0f ? NX_SPRITE_ROTATED : 0u);
        c->tpag = tpag, c->color = color;
        c->a = x, c->b = y, c->c = ox, c->d = oy, c->e = 1.0f, c->f = 1.0f, c->g = ang, c->h = h;
        nxBucketPush(nx, ci, c->op, c->mask, 0u);
    }
    if (bottom != 0u) {
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        c->op = NX_OP_VINE_EXT;
        c->mask = bottom, c->customIdx = (uint8_t) k;
        c->flags = crisp;
        c->tpag = tpag, c->color = color;
        c->a = x, c->b = y, c->c = ox, c->d = oy, c->e = ang, c->f = cs, c->g = sn, c->h = h;
        nxBucketPush(nx, ci, c->op, c->mask, 0u);
    }
    return true;
}
#endif

static NX_M0B_COLD void nxDrawSpritePartColor(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                                              float x, float y, float xs, float ys, float ang, float px, float py,
                                              uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4, float alpha) {
    NxState* nx = nxState;
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    M0b* m = m0bState;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1); // (m0bTcDrawSpritePartColor's query)
    q.kind = M0B_TC_G_PART, q.g[0] = sx, q.g[1] = sy, q.g[2] = sw, q.g[3] = sh, q.g[4] = xs, q.g[5] = ys, q.g[6] = ang;
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOT_PC, &q, 0u, true, NX_ROOM_CMDS(true, nx, 1u), 10u, 0u, &am, &fs, &df, &grpRes,
                               &why, &detail, 1u);
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawSpritePartColor(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, c1, c2, c3, c4, alpha);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawSpritePartColor(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, c1, c2, c3, c4, alpha));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 1u, svcGetSystemTick() - ps0);
        return;
    }
    M0bTc* t = m0bTc;
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    uint32_t ao = nx->auxN;
    nx->aux[ao+0]=sx; nx->aux[ao+1]=sy; nx->aux[ao+2]=sw; nx->aux[ao+3]=sh; nx->aux[ao+4]=px; nx->aux[ao+5]=py;
    nx->aux[ao+6]=nxU32ToF(c1); nx->aux[ao+7]=nxU32ToF(c2); nx->aux[ao+8]=nxU32ToF(c3); nx->aux[ao+9]=nxU32ToF(c4);
    nx->auxN = ao + 10u;
    NxCmd tmpl;
    tmpl.op = NX_OP_SPRITE_PARTC; tmpl.flags = 0; tmpl.tpag = tpag; tmpl.color = 0;
    tmpl.a = x; tmpl.b = y; tmpl.c = xs; tmpl.d = ys; tmpl.e = ang; tmpl.u0 = ao; tmpl.u1 = 0;
    nhEmitCopies(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}

static NX_M0B_COLD void nxDrawSpritePos(Renderer* r, int32_t tpag, float x1, float y1, float x2, float y2,
                                        float x3, float y3, float x4, float y4, float alpha) {
    NxState* nx = nxState;
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    M0b* m = m0bState;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x1, y1, alpha, 1); // (m0bTcDrawSpritePos's query)
    M0B_TC_QUAD(q, 0.0f, 0.0f, x1, y1, x2, y2, x3, y3, x4, y4);
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOT_POS, &q, 0u, true, NX_ROOM_CMDS(true, nx, 1u), 8u, 0u, &am, &fs, &df, &grpRes,
                               &why, &detail, 1u);
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawSpritePos(r, tpag, x1, y1, x2, y2, x3, y3, x4, y4, alpha);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawSpritePos(r, tpag, x1, y1, x2, y2, x3, y3, x4, y4, alpha));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 1u, svcGetSystemTick() - ps0);
        return;
    }
    M0bTc* t = m0bTc;
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    uint32_t ao = nx->auxN;
    nx->aux[ao+0]=x1; nx->aux[ao+1]=y1; nx->aux[ao+2]=x2; nx->aux[ao+3]=y2;
    nx->aux[ao+4]=x3; nx->aux[ao+5]=y3; nx->aux[ao+6]=x4; nx->aux[ao+7]=y4;
    nx->auxN = ao + 8u;
    NxCmd tmpl;
    tmpl.op = NX_OP_SPRITE_POS; tmpl.flags = 0; tmpl.tpag = tpag; tmpl.color = 0;
    tmpl.a = 0; tmpl.b = 0; tmpl.c = 0; tmpl.d = 0; tmpl.e = 0; tmpl.u0 = ao; tmpl.u1 = 0;
    nhEmitCopies(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}

// Defer routed rectangles (filled + outline, e.g. Asriel t14 Hyper Goner's whole-screen 1,808 outline syncs, 146.7 ms!)
// so opaque covers stay in the frame buffer for exact backward occlusion culling inside nxReplayPass!
static NX_M0B_COLD bool nhTryDeferRoutedRect(NxState* nx, M0bTc* t, M0b* m, Renderer* r,
                                             float x1, float y1, float x2, float y2,
                                             uint32_t color, float alpha, bool covers, bool outline) {
    if ((CtrNeonX_mask & NH_DEFER_ROUTE) == 0u || !nx->curState.plainWorld || nx->logicalArmed != 0u ||
        m->frame.route != COMPOSE_ROUTE_COMPOSED || (m->frame.observersRuntime != 0 && nx->rbFrame == 0u)) {
        return false;
    }
    M0bTcDraw q = M0B_TC_Q(r, outline ? COMPOSE_CALL_PRIMITIVE : COMPOSE_CALL_RECT, -1, x1, y1, alpha, 1);
    q.kind = M0B_TC_G_RECT;
    q.g[0] = x2; q.g[1] = y2; q.g[2] = outline ? 1.0f : 0.0f;
    TwoCamDrawSite ds;
    memset(&ds, 0, sizeof(ds));
    m0bTcSite(&q, &ds);
    if (ds.site.object < NX_MAX_OBJS && m0bTcExcTracked(m, (uint16_t) ds.site.object)) return false;
    ComposeOperands op;
    if (!m0bTcOperands(&ds, &op) || q.excFault != 0) return false;
    const Instance* inst = (const Instance*) ds.instance;
    uint32_t instId = inst != nullptr ? (uint32_t) inst->instanceId : 0u;
    ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0u };
    ComposeResolved res;
    Compose_resolve(&m->frame, &ds.site, instId, &op, &target, &m->cls, t->seq, &res);
    if (res.status == COMPOSE_RESOLVED_INVALID_EXCURSION || res.status == COMPOSE_RESOLVED_PASS ||
        res.clears != 0 || res.source != COMPOSE_SOURCE_NONE || res.observers != 0 ||
        (res.writes & COMPOSE_WRITE_REFUSED) != 0) {
        return false;
    }
    if (res.resolver != 0xFFFFu && Compose_caseExtend(m->frame.interval, res.resolver) != COMPOSE_EXTEND_NONE) {
        return false;
    }
    const ComposeFrame* f = &m->frame;
    uint32_t cnt = res.count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res.count;
    uint32_t emitN = 0u;
    uint8_t fillPanels = 0;
    for (uint32_t k = 0; k < cnt; k++) {
        const ComposePiece* p = &res.pieces[k];
        if (p->panel >= COMPOSE_PANELS ||
            (p->op != COMPOSE_OP_TRANSLATE && (outline || p->op != COMPOSE_OP_FILL)) ||
            (p->flags & (COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_GATED)) != 0 ||
            (p->panel == COMPOSE_PANEL_TOP && (p->clipRect.x0 < 40 || p->clipRect.x1 > 360))) {
            return false;
        }
        if (p->op == COMPOSE_OP_FILL) {
            int16_t clip[4];
            uint8_t bit = (uint8_t) (1u << p->panel);
            if (!covers || p->alpha != 255u || (fillPanels & bit) != 0 ||
                !CtrNeonX_panelClip(r, p->panel, clip) || p->clipRect.x0 != clip[0] || p->clipRect.y0 != clip[1] ||
                p->clipRect.x1 != clip[2] || p->clipRect.y1 != clip[3]) return false;
            fillPanels |= bit;
        } else {
            if ((float) (int16_t) p->dx != p->dx || (float) (int16_t) p->dy != p->dy) return false;
            if (p->alpha != 0u && p->clipRect.x0 < p->clipRect.x1 && p->clipRect.y0 < p->clipRect.y1) emitN++;
        }
    }
    if (fillPanels != 0u) {
        if (emitN != 0u || nx->cmdN == NX_MAX_CMDS) return false;
        nxRecordPanelFill(nx, fillPanels, color, alpha);
    } else if (emitN > 0u) {
        if (nx->cmdN + emitN > NX_MAX_CMDS ||
            nx->customSetN + emitN > NX_MAX_CUSTOM_SET || nx->extraCamN + emitN > NX_MAX_EXTRA_CAMS) {
            return false;
        }
        nhEnsureNotGroup(nx, m);
        uint32_t bcN = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
        uint32_t svCmd = nx->cmdN, svCs = nx->customSetN, svEc = nx->extraCamN;
        uint32_t svBkt[NX_BUCKETS_N];
        memcpy(svBkt, nx->bucketN, sizeof(svBkt));
        for (uint32_t k = 0; k < cnt; k++) {
            const ComposePiece* p = &res.pieces[k];
            if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
            bool isBot = (p->panel == COMPOSE_PANEL_BOTTOM);
            TwoCamCamera cam = { 0 };
            cam.on = 1u;
            cam.panel = isBot ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
            cam.dx = (int16_t) p->dx;
            cam.dy = (int16_t) p->dy;
            cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
            cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
            uint8_t tg = 0u;
            for (uint32_t bi = 0; bi < bcN; bi++) {
                const TwoCamCamera* bc = &t->pair.cam[bi];
                if (bc->on && bc->panel == cam.panel && bc->dx == cam.dx && bc->dy == cam.dy &&
                    memcmp(bc->clip, cam.clip, sizeof(cam.clip)) == 0) {
                    tg = (uint8_t) (1u << bi); break;
                }
            }
            if (tg == 0u) tg = nxAddCustomSet(nx, &cam, 1u);
            if (tg == 0u) {
                nx->cmdN = svCmd; nx->customSetN = svCs; nx->extraCamN = svEc;
                memcpy(nx->bucketN, svBkt, sizeof(svBkt));
                return false;
            }
            float ea = p->alpha == 255u ? alpha : alpha * ((float) p->alpha * (1.0f / 255.0f));
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            bool keeps = outline && CtrThinart_keepsSamples(r); // (main's thinart answer, as nxDrawRectangle's)
            c->op = NX_OP_RECT; c->tpag = 0; c->color = color;
            c->flags = outline ? (keeps ? 1u | NX_RECT_KEEPS : 1u) : 0u;
            nxPushMask(c, tg);
            c->a = x1; c->b = y1; c->c = x2; c->d = y2;
            c->e = 0.0f; c->u0 = 0u; c->u1 = 0u; c->h = ea;
            if (!outline && ea >= 1.0f && covers) nx->hasOpaqueCover = 1u;
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
        }
    }
    Compose_commit(&m->cls, f, &res);
    if (res.landed != 0) m0bTcLand(&ds);
    t->seq++; t->n.draws++;
    CtrNeonX_clearUtkRun();
    return true;
}

// A bone piece's rectangle or line left to the cameras in the recorded view (they draw it under its owner, where
// bonepulse moves it): the pending slice drained first. An owner refusal (bonepulse's list not looked up yet, or a line:
// no recorded line carries the move). Outside the view, or mid-flush, admission hands the draw to the cameras unsynced.
static NX_M0B_COLD void nxBoneSync(NxState* nx) {
    nx->admSlot = NX_SLOTS;
    nxSync(nx, NX_WHY_OWNER, NX_TERM_BONE);
}

// A bone piece's recorded rectangle: its copies (from c0; any group close the emitter wrote first stays as it is) become
// NX_OP_RECT_SNAP with its owner's place, read once here, so each copy's replay moves it as bonepulse would have. A
// reader frame's logical copy (mask 0) too: the synchronous mirror draws it through bonepulse in the owner's Draw event
// on Slice 2 (the application surface's grid), so the logical pass moves it the same way (one aux pair a draw, the 2
// floats nxDrawRectangle's admission asked for).
static NX_M0B_COLD void nxBoneRectSnap(NxState* nx, uint32_t c0, uint32_t axes, const Instance* owner) {
    const uint32_t at = nx->auxN;
    for (uint32_t ci = c0; nx->cmdN > ci; ci++) {
        NxCmd* c = &nx->cmds[ci];
        if (c->op != NX_OP_RECT) continue;
        if (nx->auxN == at) {
            nx->aux[nx->auxN++] = owner->x;
            nx->aux[nx->auxN++] = owner->y;
        }
        c->op = NX_OP_RECT_SNAP; c->u0 = at; c->u1 = axes;
    }
}

static NX_M0B_CODE void nxDrawRectangle(Renderer* r, float x1, float y1, float x2, float y2,
                                        uint32_t color, float alpha, bool outline) {
    NxState* nx = nxState;
    M0bTc* t = m0bTc; M0b* m = m0bState;
    float low, high;
    uint8_t call = (uint8_t) m0bRuleRect(outline, &low, &high);
    float loX = (x1 < x2 ? x1 : x2) - low, hiX = (x1 < x2 ? x2 : x1) + high;
    float loY = (y1 < y2 ? y1 : y2) - low, hiY = (y1 < y2 ? y2 : y1) + high;
    const ComposeFrame* f = &m->frame;
    bool covers = !outline && loX <= f->viewX + 1.0f && loY <= f->viewY + 1.0f &&
                  hiX + 1.0f >= f->viewR && hiY + 1.0f >= f->viewB;
    M0bTcDraw q = M0B_TC_Q(r, call, -1, x1, y1, alpha, 1); // (m0bTcDrawRectangle's query)
    q.kind = M0B_TC_G_RECT, q.g[0] = x2, q.g[1] = y2, q.g[2] = outline ? 1.0f : 0.0f;
    const bool flash = !covers && !outline && color == 0xffffffu;
    uint32_t why, detail, grpRes;
    float am;
    uint8_t fill;
    NxFadeSplit fs;
    const Instance* boneOwner = nxOwner(r);
    uint32_t boneAxes = CtrNeonX_boneGeom(r, (const void*) nx->inner->drawRectangle, boneOwner);
    // A covering primitive may be a panel fill in the native resolver. Leave that choice to the cameras.
    bool allowRectCache = !covers || ((CtrNeonX_mask & NH_RULE_V3B) != 0u);
    // A bone piece's rectangle (a bone's shaft) moves with the piece in its owner's Draw event (bonepulse, under the
    // cameras): recorded with the owner's place, replayed moved (NX_OP_RECT_SNAP); never routed.
    if (__builtin_expect(boneAxes == NX_BONE_UNLISTED || (boneAxes != 0u && covers), 0) &&
        nx->inView && nx->onApp && !nx->inFlush) {
        nxBoneSync(nx);
        nx->prevTc.drawRectangle(r, x1, y1, x2, y2, color, alpha, outline);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawRectangle(r, x1, y1, x2, y2, color, alpha, outline));
        nxAfterSync(nx, r);
        return;
    }
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOTS, &q, covers ? NX_ALLOW_FILL : flash ? NX_STRIKE_FLASH_RECT : 0u, allowRectCache,
                               NX_ROOM_CMDS(true, nx, 1u), boneAxes != 0u ? 2u : 0u, 0u, &am, &fs, &fill, &grpRes, &why,
                               &detail, 2u);
    // Neon-H R9-R12: a routed rectangle is recorded by its own resolve instead of synced.
    if (tag == 0xFEu && why == NX_WHY_ROUTE && boneAxes == 0u &&
        nhTryDeferRoutedRect(nx, t, m, r, x1, y1, x2, y2, color, alpha, covers, outline)) {
        if (flash && nxStrikeBypass(nx, m, r, boneOwner, call, -1, alpha) >= 0) nx->strikeRefused++;
        return;
    }
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        if (flash && nxStrikeBypass(nx, m, r, boneOwner, call, -1, alpha) >= 0) nx->strikeRefused++;
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawRectangle(r, x1, y1, x2, y2, color, alpha, outline);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawRectangle(r, x1, y1, x2, y2, color, alpha, outline));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 2u, svcGetSystemTick() - ps0);
        return;
    }
    if (__builtin_expect(tag == 0xfbu, 0) && flash && nxStrikeBypass(nx, m, r, boneOwner, call, -1, alpha) >= 0) nx->strikeRefused++;
    t->seq++; t->n.draws++;
    if (fill != 0u) nxRecordPanelFill(nx, fill, color, alpha);
    if (tag != 0xFFu || nx->logicalArmed != 0u) {
        if (tag != 0xFFu && covers && !outline && alpha * am >= 1.0f && tag != 0xFBu) nx->hasOpaqueCover = 1u;
        const uint32_t c0 = nx->cmdN;
        NxCmd tmpl;
        tmpl.op = NX_OP_RECT; tmpl.tpag = 0; tmpl.color = color;
        tmpl.flags = outline ? (CtrThinart_keepsSamples(r) ? 1u | NX_RECT_KEEPS : 1u) : 0u; // the Draw's thinart answer
        tmpl.a = x1; tmpl.b = y1; tmpl.c = x2; tmpl.d = y2; tmpl.e = 0; tmpl.u0 = 0; tmpl.u1 = 0;
        nhEmitCopies(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
        if (__builtin_expect(boneAxes != 0u, 0)) nxBoneRectSnap(nx, c0, boneAxes, boneOwner);
    }
}

static NX_M0B_COLD void nxDrawRectangleColor(Renderer* r, float x1, float y1, float x2, float y2,
                                             uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4,
                                             float alpha, bool outline) {
    NxState* nx = nxState;
    M0bTc* t = m0bTc; M0b* m = m0bState;
    uint8_t call = (uint8_t) (outline ? COMPOSE_CALL_PRIMITIVE : COMPOSE_CALL_RECT);
    M0bTcDraw q = M0B_TC_Q(r, call, -1, x1, y1, alpha, 1); // (m0bTcDrawRectangleColor's query)
    q.kind = M0B_TC_G_RECT, q.g[0] = x2, q.g[1] = y2, q.g[2] = outline ? 1.0f : 0.0f;
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOTS, &q, 0u, true, NX_ROOM_CMDS(true, nx, 1u), 4u, 0u, &am, &fs, &df, &grpRes, &why,
                               &detail, 2u);
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        nx->prevTc.drawRectangleColor(r, x1, y1, x2, y2, c1, c2, c3, c4, alpha, outline);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawRectangleColor(r, x1, y1, x2, y2, c1, c2, c3, c4, alpha, outline));
        nxAfterSync(nx, r);
        return;
    }
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    uint32_t ao = nx->auxN;
    nx->aux[ao+0]=nxU32ToF(c1); nx->aux[ao+1]=nxU32ToF(c2); nx->aux[ao+2]=nxU32ToF(c3); nx->aux[ao+3]=nxU32ToF(c4);
    nx->auxN = ao + 4u;
    NxCmd tmpl;
    tmpl.op = NX_OP_RECT_COLOR; tmpl.flags = outline ? 1u : 0u; tmpl.tpag = 0; tmpl.color = 0;
    tmpl.a = x1; tmpl.b = y1; tmpl.c = x2; tmpl.d = y2; tmpl.e = 0; tmpl.u0 = ao; tmpl.u1 = 0;
    nhEmitCopies(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}

NX_M0B_INL void nxDrawLineT(Renderer* r, float x1, float y1, float x2, float y2,
                            float width, uint32_t color, float alpha, const bool rb) {
    NxState* nx = nxState;
    M0bTc* t = m0bTc; M0b* m = m0bState;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1); // (m0bTcDrawLine's query)
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, M0B_LINE(width), M0B_LINE(width), x1, y1, x2, y2);
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    if (__builtin_expect(CtrNeonX_boneGeom(r, (const void*) nx->inner->drawLine, nxOwner(r)) != 0u, 0) && nx->inView &&
        nx->onApp && !nx->inFlush) {
        nxBoneSync(nx);
        nx->prevTc.drawLine(r, x1, y1, x2, y2, width, color, alpha);
        NX_LOGICAL_MIRROR_RB(rb, nx, r, nx->inner->drawLine(r, x1, y1, x2, y2, width, color, alpha));
        nxAfterSync(nx, r);
        return;
    }
    // The ordinary recorder's site-rule hit (nhResolveOtherEx) taken inline, for placements whose lookup does nothing
    // the command below does not then take, or nothing at all: a fixed mask (kind 1), a custom set (kind 2: made once a
    // slice, which the room below holds, credited and recorded under), a committed cull (kind 3) or a hazard latch (kind
    // 7, which credits only when it answers). A fade split or a group run (kinds 4 and 6) credits and makes camera sets
    // for copies only nxAdmitOther records: left to it untouched, so a line is admitted, credited and allocated for
    // once. The room is made first, as nxAdmitOther's own (a drain before any credit; nxAdmitOther then finds the room
    // and drains no second time).
    if (__builtin_expect((CtrAsr_spikeOff & NH_ASR_FAST_LINE) == 0u && nx->inView && nx->onApp && !nx->inFlush &&
                         nx->grpOpen == 0u && t->pair.drawHookOn != 0 &&
                         (CtrNeonX_mask & NX_OBJ_PERSIST) != 0u && (CtrNeonX_mask & (NH_RULE_V2 | NH_RULE_V3)) != 0u &&
                         nxRoomFor(nx, NX_ROOM_CMDS(rb, nx, 1u), 0u, 0u), 0)) {
        const Runner* runner = r->runner;
        const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
        const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
        uint16_t obj = 0;
        if (inst != nullptr && !nxExcOwned(m, inst) && vm->currentEventType == EVENT_DRAW &&
            vm->currentEventSubtype != 64 && vm->currentEventSubtype != 74 && vm->currentEventSubtype != 75 &&
            m0bTcFastObj(m, vm, inst, &obj) && obj < NX_MAX_OBJS) {
            uint32_t sk = m0bTcFastKey(m, COMPOSE_EVENT_DRAW, COMPOSE_CALL_PRIMITIVE, -1);
            const NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
            // The ordinary recorder's bounds for this rule (q's, as the composer gets them: nhResolveOther's qb), for a
            // placement whose lookup leaves nothing the recorded line does not take.
            const NxPlaceMap* pm = sr->place0 < COMPOSE_MAX_PLACEMENTS ? &nx->placeMap[sr->place0] : nullptr;
            NxQBox qb;
            qb.done = 0;
            if (sr->gen == nx->topoGen && sr->obj == obj && sr->key == sk && sr->kind == NX_OR_PLACE &&
                pm != nullptr && pm->placeGen == nx->placeGen &&
                (pm->kind == 1u || pm->kind == 2u || pm->kind == 3u || pm->kind == 7u)) nhQBounds(&q, &qb);
            const bool qbox = qb.done != 0 && qb.kind == COMPOSE_BOUNDS_ACTUAL;
            if (__builtin_expect(qb.done != 0 &&
                                 nhStayMarginOk(&m->frame, (sr->flags & 1u) != 0u, (sr->flags & 2u) != 0u,
                                                qb.b[0], qb.b[1], qb.b[2], qb.b[3], qbox, qbox), 1)) {
                float fam = 1.0f;
                NxFadeSplit ffs;
                ffs.count = 0; ffs.grpMask = 0;
                // (0xFD only from a latch that does not answer, before any credit, a kind 2 set always fitting the room
                // above: nxAdmitOther's then, as for any other line)
                uint8_t pt = nhLookupPlaceLatch(nx, t, m, inst, sr->place0, qb.b[3], qbox, &fam, &ffs);
                if (pt < 0xFBu && !(NX_RB_ARMED(rb, nx) && fam != 1.0f)) {
                    t->seq++; t->n.draws++;
                    uint32_t ci = nx->cmdN++;
                    NxCmd* c = &nx->cmds[ci];
                    c->op = NX_OP_LINE; c->flags = 0; c->tpag = 0; c->color = color;
                    nxPushMask(c, pt);
                    c->a = x1; c->b = y1; c->c = x2; c->d = y2; c->e = width; c->h = alpha * fam;
                    c->u0 = 0; c->u1 = 0;
                    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
                    CtrNeonX_clearUtkRun();
                    NX_ASR_COUNT(lineRecHit);
                    return;
                }
                if (pt == 0xFFu) {
                    t->seq++; t->n.draws++;
                    if (NX_RB_ARMED(rb, nx)) {
                        uint32_t li = nx->cmdN++;
                        NxCmd* cl = &nx->cmds[li];
                        cl->op = NX_OP_LINE; cl->flags = 0; cl->tpag = 0; cl->color = color;
                        cl->mask = 0u; cl->customIdx = 0u;
                        cl->a = x1; cl->b = y1; cl->c = x2; cl->d = y2; cl->e = width; cl->h = alpha;
                        cl->u0 = 0; cl->u1 = 0;
                    }
                    CtrNeonX_clearUtkRun();
                    NX_ASR_COUNT(lineRecHit);
                    return;
                }
            }
        }
    }
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOTS, &q, 0u, true, NX_ROOM_CMDS(rb, nx, 1u), 0u, 0u, &am, &fs, &df, &grpRes, &why,
                               &detail, 3u);
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawLine(r, x1, y1, x2, y2, width, color, alpha);
        NX_LOGICAL_MIRROR_RB(rb, nx, r, nx->inner->drawLine(r, x1, y1, x2, y2, width, color, alpha));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 3u, svcGetSystemTick() - ps0);
        return;
    }
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && !NX_RB_ARMED(rb, nx)) return;
    NxCmd tmpl;
    tmpl.op = NX_OP_LINE; tmpl.flags = 0; tmpl.tpag = 0; tmpl.color = color;
    tmpl.a = x1; tmpl.b = y1; tmpl.c = x2; tmpl.d = y2; tmpl.e = width; tmpl.u0 = 0; tmpl.u1 = 0;
    (rb ? nhEmitCopies : nhEmitCopiesPlain)(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}
static NX_M0B_COLD void nxDrawLine(Renderer* r, float x1, float y1, float x2, float y2,
                                   float width, uint32_t color, float alpha) {
    nxDrawLineT(r, x1, y1, x2, y2, width, color, alpha, true);
}
static NX_M0B_CODE void nxDrawLinePlain(Renderer* r, float x1, float y1, float x2, float y2,
                                        float width, uint32_t color, float alpha) {
    nxDrawLineT(r, x1, y1, x2, y2, width, color, alpha, false);
}

static NX_M0B_COLD void nxDrawLineColor(Renderer* r, float x1, float y1, float x2, float y2,
                                        float width, uint32_t c1, uint32_t c2, float alpha) {
    NxState* nx = nxState;
    M0bTc* t = m0bTc; M0b* m = m0bState;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1); // (m0bTcDrawLineColor's query)
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, M0B_LINE(width), M0B_LINE(width), x1, y1, x2, y2);
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    if (__builtin_expect(CtrNeonX_boneGeom(r, (const void*) nx->inner->drawLineColor, nxOwner(r)) != 0u, 0) &&
        nx->inView && nx->onApp && !nx->inFlush) {
        nxBoneSync(nx);
        nx->prevTc.drawLineColor(r, x1, y1, x2, y2, width, c1, c2, alpha);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawLineColor(r, x1, y1, x2, y2, width, c1, c2, alpha));
        nxAfterSync(nx, r);
        return;
    }
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOTS, &q, 0u, true, NX_ROOM_CMDS(true, nx, 1u), 0u, 0u, &am, &fs, &df, &grpRes, &why,
                               &detail, 3u);
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        nx->prevTc.drawLineColor(r, x1, y1, x2, y2, width, c1, c2, alpha);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawLineColor(r, x1, y1, x2, y2, width, c1, c2, alpha));
        nxAfterSync(nx, r);
        return;
    }
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    NxCmd tmpl;
    tmpl.op = NX_OP_LINE_COLOR; tmpl.flags = 0; tmpl.color = c1; tmpl.tpag = (int32_t) c2;
    tmpl.a = x1; tmpl.b = y1; tmpl.c = x2; tmpl.d = y2; tmpl.e = width; tmpl.u0 = 0; tmpl.u1 = 0;
    nhEmitCopies(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}

static NX_M0B_COLD void nxDrawTriangle(Renderer* r, float x1, float y1, float x2, float y2, float x3, float y3,
                                       uint32_t c1, uint32_t c2, uint32_t c3, float alpha, bool outline) {
    NxState* nx = nxState;
    M0bTc* t = m0bTc; M0b* m = m0bState;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1); // (m0bTcDrawTriangle's query)
    M0B_TC_QUAD(q, outline ? 1.0f : 0.0f, outline ? 2.0f : 1.0f, x1, y1, x2, y2, x3, y3, x3, y3);
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    uint8_t tag = nxAdmitOther(nx, r, NX_SLOTS, &q, 0u, true, NX_ROOM_CMDS(true, nx, 1u), 3u, 0u, &am, &fs, &df, &grpRes, &why,
                               &detail, 4u);
    // Defer COMPOSE_EXTEND triangles via m0bRuleExtendTriangle (kills G256 final body 396 syncs!): an extend
    // refusal (nothing credited) whose pieces are all whole-pixel translates is recorded here, past its own commit.
    if (__builtin_expect(tag == 0xFEu && why == NX_WHY_EXTEND, 0) && !outline && (CtrNeonX_mask & NH_DEFER_ROUTE) != 0u &&
        nx->curState.plainWorld && nx->logicalArmed == 0u && m->frame.route == COMPOSE_ROUTE_COMPOSED &&
        (m->frame.observersRuntime == 0 || nx->rbFrame != 0u)) {
        M0bTcDraw eq = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1);
        M0B_TC_QUAD(eq, 0.0f, 1.0f, x1, y1, x2, y2, x3, y3, x3, y3);
        TwoCamDrawSite ds;
        memset(&ds, 0, sizeof(ds));
        m0bTcSite(&eq, &ds);
        ComposeOperands op;
        if ((ds.site.object >= NX_MAX_OBJS || !m0bTcExcTracked(m, (uint16_t) ds.site.object)) &&
            m0bTcOperands(&ds, &op) && eq.excFault == 0) {
            const Instance* inst = (const Instance*) ds.instance;
            uint32_t instId = inst != nullptr ? (uint32_t) inst->instanceId : 0u;
            ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0u };
            ComposeResolved res;
            Compose_resolve(&m->frame, &ds.site, instId, &op, &target, &m->cls, t->seq, &res);
            uint32_t ext = res.resolver != 0xFFFFu ? Compose_caseExtend(m->frame.interval, res.resolver) : COMPOSE_EXTEND_NONE;
            uint32_t cnt = res.count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res.count;
            if (res.status != COMPOSE_RESOLVED_INVALID_EXCURSION && res.status != COMPOSE_RESOLVED_PASS &&
                res.clears == 0 && res.source == COMPOSE_SOURCE_NONE && res.observers == 0 &&
                (res.writes & COMPOSE_WRITE_REFUSED) == 0 && ext != COMPOSE_EXTEND_NONE) {
                bool ok = true;
                uint32_t emitN = 0u;
                for (uint32_t k = 0; k < cnt; k++) {
                    const ComposePiece* p = &res.pieces[k];
                    if (p->panel >= COMPOSE_PANELS || p->op != COMPOSE_OP_TRANSLATE ||
                        (p->flags & (COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_GATED)) != 0 ||
                        (p->alpha != 0u && p->alpha != 255u) ||
                        (float) (int16_t) p->dx != p->dx || (float) (int16_t) p->dy != p->dy ||
                        (p->panel == COMPOSE_PANEL_TOP && (p->clipRect.x0 < 40 || p->clipRect.x1 > 360))) {
                        ok = false; break;
                    }
                    if (p->alpha != 0u && p->clipRect.x0 < p->clipRect.x1 && p->clipRect.y0 < p->clipRect.y1) emitN++;
                }
                if (ok && (emitN == 0u || (nx->cmdN + emitN <= NX_MAX_CMDS && nx->auxN + 3u <= NX_MAX_AUX &&
                                           nx->customSetN + emitN <= NX_MAX_CUSTOM_SET &&
                                           nx->extraCamN + emitN <= NX_MAX_EXTRA_CAMS))) {
                    float xy[6] = { x1, y1, x2, y2, x3, y3 };
                    m0bRuleExtendTriangle(ext, false, res.pieces, cnt, m->frame.viewY, m->frame.cy, xy);
                    if (emitN > 0u) {
                        nhEnsureNotGroup(nx, m);
                        uint32_t ao = nx->auxN;
                        nx->aux[ao + 0] = nxU32ToF(c1);
                        nx->aux[ao + 1] = nxU32ToF(c2);
                        nx->aux[ao + 2] = nxU32ToF(c3);
                        nx->auxN = ao + 3u;
                        uint32_t bcN = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
                        for (uint32_t k = 0; k < cnt; k++) {
                            const ComposePiece* p = &res.pieces[k];
                            if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
                            TwoCamCamera cam;
                            cam.on = 1u;
                            cam.panel = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
                            cam.dx = (int16_t) p->dx; cam.dy = (int16_t) p->dy;
                            cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
                            cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
                            uint8_t tg = 0u;
                            for (uint32_t bi = 0; bi < bcN; bi++) {
                                const TwoCamCamera* bc = &t->pair.cam[bi];
                                if (bc->on && bc->panel == cam.panel && bc->dx == cam.dx && bc->dy == cam.dy &&
                                    memcmp(bc->clip, cam.clip, sizeof(cam.clip)) == 0) {
                                    tg = (uint8_t) (1u << bi); break;
                                }
                            }
                            if (tg == 0u) tg = nxAddCustomSet(nx, &cam, 1u);
                            if (tg == 0u) { ok = false; break; }
                            uint32_t ci = nx->cmdN++;
                            NxCmd* c = &nx->cmds[ci];
                            c->op = NX_OP_TRIANGLE; c->flags = 0u; c->tpag = 0; c->color = 0;
                            nxPushMask(c, tg);
                            c->a = xy[0]; c->b = xy[1]; c->c = xy[2]; c->d = xy[3]; c->e = xy[4]; c->f = xy[5];
                            c->u1 = ao; // (u0 is f's storage: NxCmd's union)
                            c->h = p->alpha == 255u ? alpha : alpha * ((float) p->alpha * (1.0f / 255.0f));
                            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
                        }
                    }
                    if (ok) {
                        Compose_commit(&m->cls, &m->frame, &res);
                        if (res.landed != 0) m0bTcLand(&ds);
                        t->seq++; t->n.draws++;
                        CtrNeonX_clearUtkRun();
                        return;
                    }
                }
            }
        }
    }
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawTriangle(r, x1, y1, x2, y2, x3, y3, c1, c2, c3, alpha, outline);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawTriangle(r, x1, y1, x2, y2, x3, y3, c1, c2, c3, alpha, outline));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 4u, svcGetSystemTick() - ps0);
        return;
    }
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    uint32_t ao = nx->auxN;
    nx->aux[ao+0]=nxU32ToF(c1); nx->aux[ao+1]=nxU32ToF(c2); nx->aux[ao+2]=nxU32ToF(c3);
    nx->auxN = ao + 3u;
    NxCmd tmpl;
    tmpl.op = NX_OP_TRIANGLE; tmpl.flags = outline ? 1u : 0u; tmpl.tpag = 0; tmpl.color = 0;
    tmpl.a = x1; tmpl.b = y1; tmpl.c = x2; tmpl.d = y2; tmpl.e = x3; tmpl.f = y3; tmpl.u1 = ao;
    nhEmitCopies(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}

// The applied keys are Smalltext's resolved/locked keys, not the requested menu values.
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
extern uint32_t CtrSc_stKeys;
#endif
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
extern bool CtrSmoothWriter_textEntry(Renderer* renderer, int32_t font, bool* hash) __attribute__((weak));
extern bool CtrSmoothWriter_textGlyphs(const RendererVtable* table, int32_t font, bool color) __attribute__((weak));
extern void CtrSmoothWriter_cameraFrame(const Renderer* renderer) __attribute__((weak)); // (UNDERTALE Old)
extern bool CtrSmoothWriter_clearText(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale,
                                      float angleDeg, float lineSeparation) __attribute__((weak)); // (UNDERTALE Old)
extern bool CtrSmoothWriter_glyphText(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale,
                                      float angleDeg, uint32_t color, float alpha, float lineSeparation) __attribute__((weak));
static uint32_t              nhTextFontGen      __attribute__((section(".bss.neonx")));
static uint64_t              nhTextFontChecked  __attribute__((section(".bss.neonx")));
static uint64_t              nhTextFontMask     __attribute__((section(".bss.neonx")));

static NX_M0B_COLD bool nhTextProbeFont(NxState* nx, Renderer* r, int32_t fontIdx) {
    if (CtrSmoothWriter_textEntry == nullptr || nx->inner == nullptr) return false;
    if (nhTextFontGen != nx->fontGen) {
        nhTextFontChecked = nhTextFontMask = 0ULL;
        nhTextFontGen = nx->fontGen;
    }
    RendererVtable* sv = r->vtable;
    r->vtable = nx->inner; // (the table a replay calls the entry under)
    bool hash = false;
    bool stateful = !CtrSmoothWriter_textEntry(r, fontIdx, &hash) || hash;
    r->vtable = sv;
    if ((uint32_t) fontIdx < 64u) {
        uint64_t bit = 1ULL << (uint32_t) fontIdx;
        nhTextFontChecked |= bit;
        if (stateful) nhTextFontMask |= bit;
    }
    return stateful;
}

// Whether the font's text entry keeps state from call to call, the replay's own test (nhReplayTextFast): Smalltext's
// (its carry across calls, its HUD shake slots, a bubble's live writer) or a state-hash writer. A replay calls such an
// entry once a camera, the panels one after the other, never in the stock call order and count, so its text is the
// cameras' own call, in order (M5). Verdicts per font until fontGen moves (view scale, room, applied text or smoothing).
NX_M0B_INL bool nhTextStateful(NxState* nx, Renderer* r, int32_t fontIdx) {
    if (__builtin_expect((uint32_t) fontIdx < 64u && nhTextFontGen == nx->fontGen, 1)) {
        uint64_t bit = 1ULL << (uint32_t) fontIdx;
        if (__builtin_expect((nhTextFontChecked & bit) != 0ULL, 1)) return (nhTextFontMask & bit) != 0ULL;
    }
    return nhTextProbeFont(nx, r, fontIdx);
}
#endif

// A text call's way (nxDrawText, nxDrawTextColorImpl): recorded as any draw (NX_TEXT_PLAIN); made now by its stateful
// entry and recorded as the glyphs it emits (NX_TEXT_GLYPHS, nhGlyphText: Smalltext's own entry for the form, `glyphs`
// a call that entry makes in one colour, never the UI entry); or the cameras' own call (NX_TEXT_STOCK, *why and *detail:
// any other stateful entry, kept in the stock call order, M5).
enum { NX_TEXT_PLAIN, NX_TEXT_GLYPHS, NX_TEXT_STOCK };
NX_M0B_INL uint32_t nhTextWay(NxState* nx, Renderer* r, bool glyphs, bool color, uint32_t* why, uint32_t* detail) {
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    if (nx->inView && nx->onApp && !nx->inFlush && nhTextStateful(nx, r, r->drawFont)) {
        if (glyphs && (nx->logicalArmed == 0u || nxSrMode != NX_SR_OFF) && CtrSmoothWriter_textGlyphs != nullptr &&
            CtrSmoothWriter_glyphText != nullptr && CtrSmoothWriter_textGlyphs(nx->inner, r->drawFont, color)) {
            if (nxSrMode != NX_SR_REFUSE || nx->logicalArmed == 0u) return NX_TEXT_GLYPHS;
            NX_SR_COUNT(refused); // refuse the armed attempt before reserving room or asking for a placement
        }
        nx->admSlot = NX_SLOTS;
        *why = NX_WHY_HOOK;
        *detail = 4; // expected: a stateful text entry (a state-hash writer, Smalltext's UI or many-colour call)
        return NX_TEXT_STOCK;
    }
#else
    (void) nx; (void) r; (void) glyphs; (void) color; (void) why; (void) detail;
#endif
    return NX_TEXT_PLAIN;
}

// A text call's glyphs (NX_TEXT_GLYPHS) after its admission (nxAdmitOther, NX_ALLOW_GLYPHS: a plain answer whose
// cameras' puts are the stock set's, room for one atlas glyph per byte, nothing credited). Smalltext lays it out
// here, once, at its Draw, keeping stock shake slots, carry, live writer reads, HUD placement and frame-skip counts.
// The emitter records the finished glyphs as one NX_OP_GLYPHS to replay under each camera. Credit the placement
// only once Smalltext takes it. A declined layout returns 0xFE for the cameras' own call, nothing credited.
// 0xFF: recorded (or no glyph to record), or culled by the admission (mask 0: the stock entry makes no call).
static NX_M0B_COLD uint8_t nhGlyphText(NxState* nx, Renderer* r, uint8_t tag, const char* txt, float x, float y, float xs,
                                       float ys, float ang, uint32_t color, float alpha, float lineSep, uint32_t* why,
                                       uint32_t* detail) {
    if (tag >= 0xFDu) return tag;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    uint32_t ao = nx->auxN;
    NxGlyphSink sink = { .rec = &nx->aux[ao] };
    // Text that shows nothing: its layout waits for later text to need it, and it records no glyph. (A shader may paint
    // what alpha 0 hides: chroma key does.)
    bool off = 0.0f >= alpha && nx->logicalArmed == 0u && nx->curState.blendEnable && nx->curState.blendMode == bm_normal &&
               r->currentShader < 0 && CtrSmoothWriter_clearText != nullptr &&
               CtrSmoothWriter_clearText(r, txt, x, y, xs, ys, ang, lineSep);
    CtrNeonX_glyphSink = &sink;
    bool laid = off || CtrSmoothWriter_glyphText(r, txt, x, y, xs, ys, ang, color, alpha, lineSep);
    CtrNeonX_glyphSink = nullptr;
    if ((tag & 0x80u) != 0u && nx->glyphNewSet && (!laid || sink.n == 0u)) {
        // Empty or declined layouts own no command. An empty drain cannot reclaim the tentative set.
        nx->customSetN--;
        nx->extraCamN--;
    }
    if (laid) {
        if ((tag & 0x80u) != 0u) NX_SR_COUNT(moved); // (only nhGlyphMoved answers a text call with a custom set)
        nxMarkSeen(m0bTc, nx->glyphPlace, 1u);
#ifndef CTRPORT_M0B_T1
        nx->stats.glyphTexts++;
#endif
        if (sink.n == 0u) return 0xFFu;
        nx->auxN = ao + sink.n * NX_GLYPH_FLOATS;
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        *c = (NxCmd) { .op = NX_OP_GLYPHS, .flags = nx->glyphIn, .u0 = ao, .u1 = sink.n, .h = 1.0f };
        if ((tag & 0x80u) == 0) nx->glyphBaseIn |= nx->glyphIn;
        nxPushMask(c, tag);
        nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
        return 0xFFu;
    }
    if (nx->logicalArmed != 0u || (tag & 0x80u) != 0u) NX_SR_COUNT(refused); // (a screenread candidate refused)
#else
    (void) nx; (void) r; (void) txt; (void) x; (void) y; (void) xs; (void) ys; (void) ang; (void) color; (void) alpha;
    (void) lineSep;
#endif
    nx->admSlot = NX_SLOTS;
    *why = NX_WHY_HOOK;
    *detail = 4;
    return 0xFEu;
}

// A writer's glyph (a one-character string the cameras' admission recorded ordinary, under tag) recorded as positioned,
// never laid out again. A glyph that goes on the last command's line (the same tag, font, alignment, alpha, scale, angle
// and separation, its text and aux right after that command's) joins it as its next x, y and colour: NX_OP_TEXT's flags
// count the line's glyphs, and the replay draws each in order, the cameras for each glyph as its own command
// (nxReplayGlyphs, ctr_neonx_render.inc). The room for a command of its own was made by the admission.
static NX_M0B_COLD void nxTextGlyph(NxState* nx, Renderer* r, uint8_t tag, float am, char ch,
                                    float x, float y, float xs, float ys, float ang, float sep) {
    uint32_t to = nx->textN, ao = nx->auxN;
    nx->text[to] = ch; nx->text[to + 1u] = 0; nx->textN = to + 2u;
    float alpha = r->drawAlpha * am;
    if (nx->cmdN != 0u) {
        NxCmd* c = &nx->cmds[nx->cmdN - 1u];
        uint32_t n = c->flags;
        if (c->op == NX_OP_TEXT && n != 0u && n < NX_TEXT_GLYPHS_MOST && (uint32_t) c->tpag + 2u * n == to &&
            c->u1 + 4u + 3u * (n - 1u) == ao &&
            c->c == xs && c->d == ys && c->e == ang && c->f == sep && nx->aux[c->u1 + 3u] == alpha &&
            !memcmp(&nx->aux[c->u1], &r->drawFont, sizeof(int32_t)) &&
            !memcmp(&nx->aux[c->u1 + 1u], &r->drawHalign, sizeof(int32_t)) &&
            !memcmp(&nx->aux[c->u1 + 2u], &r->drawValign, sizeof(int32_t)) &&
            (uint8_t) (c->mask | c->customIdx) == tag) {
            nx->aux[ao] = x; nx->aux[ao + 1u] = y;
            memcpy(&nx->aux[ao + 2u], &r->drawColor, sizeof(r->drawColor));
            nx->auxN = ao + 3u;
            c->flags = (uint8_t) (n + 1u);
            NX_TEXT_COUNT(joined);
            return;
        }
    }
    nx->aux[ao] = nxI32ToF(r->drawFont); nx->aux[ao + 1u] = nxI32ToF(r->drawHalign);
    nx->aux[ao + 2u] = nxI32ToF(r->drawValign); nx->aux[ao + 3u] = alpha;
    nx->auxN = ao + 4u;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    *c = (NxCmd) { .op = NX_OP_TEXT, .flags = 1u, .tpag = (int32_t) to, .color = r->drawColor,
                   .a = x, .b = y, .c = xs, .d = ys, .e = ang, .f = sep, .u1 = ao, .h = 1.0f };
    nxPushMask(c, tag);
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
}

static NX_M0B_CODE void nxDrawText(Renderer* r, const char* txt, float x, float y, float xs, float ys,
                                   float ang, float lineSep) {
    if (bsTapBoxText(r, txt, y)) return;
    NxState* nx = nxState;
    M0bTc* t = m0bTc; M0b* m = m0bState;
    uint32_t len = txt != nullptr ? (uint32_t) strlen(txt) + 1u : 0u;
    const uint32_t auxStride = 4u;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TEXT, -1, x, y, 1.0f, 0); // (m0bTcDrawText's query: its first corner)
    M0B_TC_BOX(q, COMPOSE_BOUNDS_FIRST_CORNER, 0.0f, 0.0f, x, y, x, y);
    q.p0 = txt, q.g[4] = ys, q.g[5] = ang, q.g[6] = lineSep;
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    uint32_t way = txt == nullptr ? NX_TEXT_PLAIN : nhTextWay(nx, r, true, false, &why, &detail);
    bool glyphs = way == NX_TEXT_GLYPHS;
    uint8_t tag = txt == nullptr ? 0xFDu : way == NX_TEXT_STOCK ? 0xFEu
                  : nxAdmitOther(nx, r, NX_SLOTS, &q, glyphs ? NX_ALLOW_GLYPHS : 0u, true, NX_ROOM_CMDS(true, nx, 1u),
                                 glyphs ? (len - 1u) * NX_GLYPH_FLOATS : auxStride * (TWOCAM_MAX + 2u), glyphs ? 0u : len,
                                 &am, &fs, &df, &grpRes, &why, &detail, 5u);
    uint8_t pre = tag;
    if (__builtin_expect(glyphs, 0))
        tag = nhGlyphText(nx, r, tag, txt, x, y, xs, ys, ang, r->drawColor, r->drawAlpha, lineSep, &why, &detail);
    // A reader frame's text laid out once (its glyphs replay in both passes: no logical copy, no mirror, no second entry
    // call), or culled for every camera: no camera call, and the logical image takes the entry now, after the work
    // before it, as the cameras' own call would (the stateful entry made once either way).
    if (__builtin_expect(glyphs && nx->logicalArmed != 0u && (pre == 0xFFu || (pre < 0xFBu && tag == 0xFFu)), 0)) {
        t->seq++; t->n.draws++;
        if (pre != 0xFFu) {
            NX_SR_COUNT(armed);
            return;
        }
        NX_SR_COUNT(culled);
        nxSync(nx, NX_WHY_HOOK, 4u);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawText(r, txt, x, y, xs, ys, ang, lineSep));
        nxAfterSync(nx, r);
        return;
    }
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawText(r, txt, x, y, xs, ys, ang, lineSep);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawText(r, txt, x, y, xs, ys, ang, lineSep));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 5u, svcGetSystemTick() - ps0);
        return;
    }
    t->seq++; t->n.draws++;
    bool arm = nx->logicalArmed != 0u;
    if (tag == 0xFFu && !arm) return;
    if (tag < 0xFBu && !arm && !nx->grpOpen && len == 2u) {
        // A bitmap font's space draws nothing (drawTextImpl, nhReplayTextFast): nothing to record. A sprite font's may.
        if (txt[0] == ' ' && r->dataWin != nullptr && (uint32_t) r->drawFont < r->dataWin->font.count &&
            !r->dataWin->font.fonts[r->drawFont].isSpriteFont) {
            NX_TEXT_COUNT(spaces);
            return;
        }
        nxTextGlyph(nx, r, tag, am, txt[0], x, y, xs, ys, ang, lineSep);
        return;
    }
    uint32_t to = nx->textN;
    memcpy(&nx->text[to], txt, len);
    nx->textN = to + len;
    if (__builtin_expect(tag == 0xFFu, 0)) {
        uint32_t ao = nx->auxN;
        nx->aux[ao+0] = nxI32ToF(r->drawFont);
        nx->aux[ao+1] = nxI32ToF(r->drawHalign);
        nx->aux[ao+2] = nxI32ToF(r->drawValign);
        nx->aux[ao+3] = r->drawAlpha;
        nx->auxN = ao + auxStride;
        uint32_t li = nx->cmdN++;
        NxCmd* cl = &nx->cmds[li];
        cl->op = NX_OP_TEXT; cl->mask = 0u; cl->customIdx = 0u;
        cl->flags = 0; cl->tpag = (int32_t) to; cl->color = r->drawColor;
        cl->a = x; cl->b = y; cl->c = xs; cl->d = ys; cl->e = ang; cl->f = lineSep; cl->u1 = ao; cl->h = 1.0f;
        return;
    }
    if (__builtin_expect(tag == 0xFBu, 0)) {
        if (grpRes == 1u) {
            uint32_t ao = nx->auxN;
            nx->aux[ao+0] = nxI32ToF(r->drawFont);
            nx->aux[ao+1] = nxI32ToF(r->drawHalign);
            nx->aux[ao+2] = nxI32ToF(r->drawValign);
            nx->aux[ao+3] = r->drawAlpha;
            nx->auxN = ao + auxStride;
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_TEXT; c->mask = 0x40u; c->customIdx = 0u;
            c->flags = 0; c->tpag = (int32_t) to; c->color = r->drawColor;
            c->a = x; c->b = y; c->c = xs; c->d = ys; c->e = ang; c->f = lineSep; c->u1 = ao; c->h = 1.0f;
            nxBucketPush(nx, ci, c->op, c->mask, 0u);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        for (uint32_t k = 0; k < fs.count; k++) {
            uint32_t ao = nx->auxN;
            nx->aux[ao+0] = nxI32ToF(r->drawFont);
            nx->aux[ao+1] = nxI32ToF(r->drawHalign);
            nx->aux[ao+2] = nxI32ToF(r->drawValign);
            nx->aux[ao+3] = r->drawAlpha * fs.mul[k];
            nx->auxN = ao + auxStride;
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_TEXT; nxPushMask(c, fs.tag[k]);
            c->flags = 0; c->tpag = (int32_t) to; c->color = r->drawColor;
            c->a = x; c->b = y; c->c = xs; c->d = ys; c->e = ang; c->f = lineSep; c->u1 = ao; c->h = 1.0f;
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            if (arm) nxMarkLogicalSkip(nx, ci);
        }
        if (arm) {
            uint32_t ao = nx->auxN;
            nx->aux[ao+0] = nxI32ToF(r->drawFont);
            nx->aux[ao+1] = nxI32ToF(r->drawHalign);
            nx->aux[ao+2] = nxI32ToF(r->drawValign);
            nx->aux[ao+3] = r->drawAlpha;
            nx->auxN = ao + auxStride;
            uint32_t li = nx->cmdN++;
            NxCmd* cl = &nx->cmds[li];
            cl->op = NX_OP_TEXT; cl->mask = 0u; cl->customIdx = 0u;
            cl->flags = 0; cl->tpag = (int32_t) to; cl->color = r->drawColor;
            cl->a = x; cl->b = y; cl->c = xs; cl->d = ys; cl->e = ang; cl->f = lineSep; cl->u1 = ao; cl->h = 1.0f;
        }
        return;
    }
    nhEnsureNotGroup(nx, m);
    uint32_t emitN = (tag == 0xFCu) ? fs.count : 1u; uint8_t book = nxTextMark(&q, tag);
    bool needLogCopy = arm && (tag == 0xFCu || am != 1.0f);
    for (uint32_t k = 0; k < emitN; k++) {
        uint32_t ao = nx->auxN;
        nx->aux[ao+0] = nxI32ToF(r->drawFont);
        nx->aux[ao+1] = nxI32ToF(r->drawHalign);
        nx->aux[ao+2] = nxI32ToF(r->drawValign);
        nx->aux[ao+3] = r->drawAlpha * (tag == 0xFCu ? fs.mul[k] : am);
        nx->auxN = ao + auxStride;
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        c->op = NX_OP_TEXT;
        nxPushMask(c, tag == 0xFCu ? fs.tag[k] : tag);
        c->flags = book; c->tpag = (int32_t) to; c->color = r->drawColor;
        c->a = x; c->b = y; c->c = xs; c->d = ys; c->e = ang; c->f = lineSep; c->u1 = ao; c->h = 1.0f;
        nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
        if (needLogCopy) nxMarkLogicalSkip(nx, ci);
    }
    if (needLogCopy) {
        uint32_t ao = nx->auxN;
        nx->aux[ao+0] = nxI32ToF(r->drawFont);
        nx->aux[ao+1] = nxI32ToF(r->drawHalign);
        nx->aux[ao+2] = nxI32ToF(r->drawValign);
        nx->aux[ao+3] = r->drawAlpha;
        nx->auxN = ao + auxStride;
        uint32_t li = nx->cmdN++;
        NxCmd* cl = &nx->cmds[li];
        cl->op = NX_OP_TEXT; cl->mask = 0u; cl->customIdx = 0u;
        cl->flags = 0; cl->tpag = (int32_t) to; cl->color = r->drawColor;
        cl->a = x; cl->b = y; cl->c = xs; cl->d = ys; cl->e = ang; cl->f = lineSep; cl->u1 = ao; cl->h = 1.0f;
    }
}

static NX_M0B_COLD void nxDrawTextColorImpl(Renderer* r, const char* txt, float x, float y, float xs, float ys,
                                            float ang, int32_t c1, int32_t c2, int32_t c3, int32_t c4,
                                            float alpha, float lineSep, bool isUI) {
    NxState* nx = nxState;
    M0bTc* t = m0bTc; M0b* m = m0bState;
    uint32_t len = txt != nullptr ? (uint32_t) strlen(txt) + 1u : 0u;
    const uint32_t auxNeed = 7u;
    // (m0bTcDrawTextColor's and m0bTcDrawTextUI's queries: the first corner; the UI entry keeps no rows)
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TEXT, -1, x, y, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_FIRST_CORNER, 0.0f, 0.0f, x, y, x, y);
    if (!isUI) q.p0 = txt, q.g[4] = ys, q.g[5] = ang, q.g[6] = lineSep;
    uint32_t why, detail, grpRes;
    float am;
    uint8_t df;
    NxFadeSplit fs;
    bool one = c1 == c2 && c2 == c3 && c3 == c4;
    uint32_t way = txt == nullptr ? NX_TEXT_PLAIN : nhTextWay(nx, r, !isUI && one, true, &why, &detail);
    bool glyphs = way == NX_TEXT_GLYPHS;
    uint8_t tag = txt == nullptr ? 0xFDu : way == NX_TEXT_STOCK ? 0xFEu
                  : nxAdmitOther(nx, r, NX_SLOTS, &q, glyphs ? NX_ALLOW_GLYPHS : 0u, true, NX_ROOM_CMDS(true, nx, 1u),
                                 glyphs ? (len - 1u) * NX_GLYPH_FLOATS : auxNeed, glyphs ? 0u : len,
                                 &am, &fs, &df, &grpRes, &why, &detail, 5u);
    uint8_t pre = tag;
    if (__builtin_expect(glyphs, 0))
        tag = nhGlyphText(nx, r, tag, txt, x, y, xs, ys, ang, (uint32_t) c1, alpha, lineSep, &why, &detail);
    if (__builtin_expect(glyphs && nx->logicalArmed != 0u && (pre == 0xFFu || (pre < 0xFBu && tag == 0xFFu)), 0)) {
        t->seq++; t->n.draws++; // (a reader frame's text: nxDrawText's)
        if (pre != 0xFFu) {
            NX_SR_COUNT(armed);
            return;
        }
        NX_SR_COUNT(culled);
        nxSync(nx, NX_WHY_HOOK, 4u);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawTextColor(r, txt, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, lineSep));
        nxAfterSync(nx, r);
        return;
    }
    if (__builtin_expect(nxCamerasDraw(nx, tag, &why, &detail), 0)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        if (isUI) {
            nx->prevTc.drawTextUI(r, txt, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, lineSep);
            NX_LOGICAL_MIRROR(nx, r, nx->inner->drawTextUI(r, txt, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, lineSep));
        } else {
            nx->prevTc.drawTextColor(r, txt, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, lineSep);
            NX_LOGICAL_MIRROR(nx, r, nx->inner->drawTextColor(r, txt, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, lineSep));
        }
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 5u, svcGetSystemTick() - ps0);
        return;
    }
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    uint32_t to = nx->textN;
    memcpy(&nx->text[to], txt, len);
    nx->textN = to + len;
    uint32_t ao = nx->auxN;
    nx->aux[ao+0]=nxI32ToF(r->drawFont);
    nx->aux[ao+1]=nxI32ToF(r->drawHalign);
    nx->aux[ao+2]=nxI32ToF(r->drawValign);
    nx->aux[ao+3]=nxI32ToF(c1); nx->aux[ao+4]=nxI32ToF(c2);
    nx->aux[ao+5]=nxI32ToF(c3); nx->aux[ao+6]=nxI32ToF(c4);
    nx->auxN = ao + auxNeed;
    NxCmd tmpl;
    tmpl.op = NX_OP_TEXT_COLOR;
    tmpl.flags = (uint8_t) (isUI ? 1u : 0u);
    tmpl.tpag = (int32_t) to; tmpl.color = 0;
    tmpl.a = x; tmpl.b = y; tmpl.c = xs; tmpl.d = ys; tmpl.e = ang; tmpl.f = lineSep; tmpl.u1 = ao;
    nhEmitCopies(nx, m, tag, grpRes, &fs, &tmpl, alpha, am);
}

static NX_M0B_COLD void nxDrawTextColor(Renderer* r, const char* txt, float x, float y, float xs, float ys,
                                        float ang, int32_t c1, int32_t c2, int32_t c3, int32_t c4,
                                        float alpha, float lineSep) {
    nxDrawTextColorImpl(r, txt, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, lineSep, false);
}
static NX_M0B_COLD void nxDrawTextUI(Renderer* r, const char* txt, float x, float y, float xs, float ys,
                                     float ang, int32_t c1, int32_t c2, int32_t c3, int32_t c4,
                                     float alpha, float lineSep) {
    nxDrawTextColorImpl(r, txt, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, lineSep, true);
}

// G100's battle room: its runner clear supplies the Bottom's colour, as Omega's does, without Omega's
// Top lease and without the Omega clear emitter (that reads Omega's room alone): a recorded whole-Bottom fill.
NX_M0B_INL bool nxG100Room(const M0b* m) {
    return m->battle.group == 100 && m->battle.room == bsState.battleRoom;
}

static NX_M0B_COLD void nxClearScreen(Renderer* r, uint32_t color, float alpha) {
    NxState* nx = nxState;
    // A clear belongs to the actual bound target. Let the stock entry handle batches, masks, and surface state.
    nxFlushNow(nx, true, NX_WHY_SURF);
    // Fork A: only an actual application_surface clear starts the logical prefix (never another target's). The drain
    // above synced every earlier slice; Slice 2 takes this clear at its next logical replay (materialized 0).
    if (nx->logicalArmed != 0u && !nx->inFlush && CtrRenderer_bsAppBound(r)) {
        nx->logicalCleared = 1u;
        nx->logicalMaterialized = 0u;
        nx->logicalClearColor = color;
        nx->logicalClearAlpha = alpha;
        nx->logicalFault = 0u;
    }
#if defined(ENABLE_WAD16)
    if (!nx->inFlush && !nx->beganPrimary && CtrRenderer_bsAppBound(r)) {
        // Only the last App clear before the primary view can supply its Bottom colour: Omega's room under its Top
        // lease, or G100's battle room (the MERCY smash sets the background white; no lease). An off-App clear cannot
        // supply OR cancel it; a black or nonopaque App clear cancels it.
        const M0b* m = m0bState;
        bool omega = CtrOmega_topLease && m->battle.room == 294 && m->frame.route == COMPOSE_ROUTE_COMPOSED;
        nx->omegaClearColor = (omega || nxG100Room(m)) && alpha == 1.0f ? color & 0xFFFFFFu : 0u;
        if (nx->omegaClearColor != 0u) {
            nx->omegaClearSeq = m0bTc->seq;
            CtrNeonX_captureState(r, &nx->omegaState); // the clear's state, not any off-App drawing's later state
        }
    }
#endif
    nx->prevTc.clearScreen(r, color, alpha);
    nxAfterSync(nx, r); // (the target and state the stock clear left)
}

// ---[ Rare draw wrappers (all in .text.neonx_cold to protect 16 KB L1I!) ]---
static NX_M0B_COLD void nxDrawTriangleFan(Renderer* r, float cx, float cy, const float* xs, const float* ys,
                                          int32_t count, uint32_t cc, uint32_t ec, float alpha) {
    NxState* nx = nxState;
    uint32_t why = NX_WHY_PRIM, detail = 0, grpRes = 0;
    float am = 1.0f;
    uint8_t df;
    NxFadeSplit fs;
    uint8_t tag = 0xFEu;
    if (!nx->inView || !nx->onApp || nx->inFlush) {
        tag = 0xFDu;
    } else if (count > 0 && count <= NX_FAN_MAX && xs != nullptr && ys != nullptr) {
        M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, cx, cy, alpha, 1); // (m0bTcDrawTriangleFan's query)
        q.kind = M0B_TC_G_POINTS, q.bk = COMPOSE_BOUNDS_ACTUAL, q.near = 0.0f, q.far = 1.0f, q.p0 = xs, q.p1 = ys,
        q.c0 = count, q.c1 = 1, q.grow = 1;
        tag = nxAdmitOther(nx, r, NX_SLOTS, &q, 0u, true, NX_ROOM_CMDS(true, nx, 1u), (uint32_t) (2 * count), 0u, &am, &fs,
                           &df, &grpRes, &why, &detail, 7u);
    }
    if (nxCamerasDraw(nx, tag, &why, &detail)) {
        uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
        nx->prevTc.drawTriangleFan(r, cx, cy, xs, ys, count, cc, ec, alpha);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawTriangleFan(r, cx, cy, xs, ys, count, cc, ec, alpha));
        nxAfterSync(nx, r);
        if (nx->prof) nhProfSyncNote(nx->prof, r, 7u, svcGetSystemTick() - ps0);
        return;
    }
    M0bTc* t = m0bTc;
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    uint32_t ao = nx->auxN;
    memcpy(&nx->aux[ao], xs, (size_t) count * sizeof(float));
    memcpy(&nx->aux[ao + (uint32_t) count], ys, (size_t) count * sizeof(float));
    nx->auxN = ao + (uint32_t) (2 * count);
    NxCmd tmpl;
    tmpl.op = NX_OP_TRIFAN; tmpl.flags = 0; tmpl.tpag = (int32_t) ec; tmpl.color = cc;
    tmpl.a = cx; tmpl.b = cy; tmpl.u0 = ao; tmpl.u1 = (uint32_t) count;
    nhEmitCopies(nx, m0bState, tag, grpRes, &fs, &tmpl, alpha, am);
}
static NX_M0B_COLD void nxDrawLines(Renderer* r, const float* xy, int32_t count, float width, uint32_t color, float alpha) {
    NxState* nx = nxState;
    uint32_t why = NX_WHY_PRIM, detail = 0, grpRes = 0;
    float am = 1.0f;
    uint8_t df;
    NxFadeSplit fs;
    uint8_t tag = 0xFEu;
    if (!nx->inView || !nx->onApp || nx->inFlush) {
        tag = 0xFDu;
    } else if (count > 0 && count <= 128 && xy != nullptr) {
        // (m0bTcDrawLines' query: its place is the first `count` of the 2 * count points, as the stock entry tells it)
        M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, 0.0f, 0.0f, alpha, 1);
        q.kind = M0B_TC_G_POINTS, q.bk = COMPOSE_BOUNDS_ACTUAL, q.near = q.far = M0B_LINE(width), q.p0 = xy, q.p1 = xy + 1,
        q.c0 = count, q.c1 = 2;
        tag = nxAdmitOther(nx, r, NX_SLOTS, &q, 0u, true, NX_ROOM_CMDS(true, nx, count), 0u, 0u, &am, &fs, &df, &grpRes, &why,
                           &detail, 3u);
    }
    if (nxCamerasDraw(nx, tag, &why, &detail)) {
        nx->prevTc.drawLines(r, xy, count, width, color, alpha);
        NX_LOGICAL_MIRROR(nx, r, nx->inner->drawLines(r, xy, count, width, color, alpha));
        nxAfterSync(nx, r);
        return;
    }
    M0bTc* t = m0bTc;
    t->seq++; t->n.draws++;
    if (tag == 0xFFu && nx->logicalArmed == 0u) return;
    for (int32_t i = 0; i < count; i++) {
        NxCmd tmpl;
        tmpl.op = NX_OP_LINE; tmpl.flags = 0; tmpl.tpag = 0; tmpl.color = color;
        tmpl.a = xy[4 * i + 0]; tmpl.b = xy[4 * i + 1]; tmpl.c = xy[4 * i + 2]; tmpl.d = xy[4 * i + 3];
        tmpl.e = width; tmpl.u0 = 0; tmpl.u1 = 0;
        nhEmitCopies(nx, m0bState, tag, grpRes, &fs, &tmpl, alpha, am);
    }
}
static NX_M0B_COLD void nxPrimitiveEnd(Renderer* r) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 6);
    // primitiveEnd consumes once-only vertex state; fail closed if emitted on app while logicalArmed.
    if (nx->logicalArmed != 0u && nx->logicalCleared != 0u && !nx->inFlush && nx->onApp != 0u && CtrRenderer_bsAppBound(r)) {
        nxLogicalMirrorFail(nx, NX_REPLAY_PUT);
    }
    uint64_t ps0 = nx->prof ? svcGetSystemTick() : 0;
    nx->prevTc.primitiveEnd(r); nxAfterSync(nx, r);
    if (nx->prof) nhProfSyncNote(nx->prof, r, 7u, svcGetSystemTick() - ps0);
}
static NX_M0B_COLD void nxDrawVertexBuffer(Renderer* r, VertexBuffer* buf, int32_t prim, int32_t tex, int32_t off, int32_t cnt) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 6);
    nx->prevTc.drawVertexBuffer(r, buf, prim, tex, off, cnt);
    NX_LOGICAL_MIRROR(nx, r, nx->inner->drawVertexBuffer(r, buf, prim, tex, off, cnt));
    nxAfterSync(nx, r);
}
static NX_M0B_COLD void nxDrawTile(Renderer* r, RoomTile* tile, float ox, float oy) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 7);
    nx->prevTc.drawTile(r, tile, ox, oy);
    NX_LOGICAL_MIRROR(nx, r, nx->inner->drawTile(r, tile, ox, oy));
    nxAfterSync(nx, r);
}
static NX_M0B_COLD void nxDrawSpriteTiled(Renderer* r, int32_t tpag, float ox, float oy, float x, float y,
                                          float xs, float ys, bool tx, bool ty, float rw, float rh, uint32_t col, float a) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 7);
    nx->prevTc.drawSpriteTiled(r, tpag, ox, oy, x, y, xs, ys, tx, ty, rw, rh, col, a);
    NX_LOGICAL_MIRROR(nx, r, nx->inner->drawSpriteTiled(r, tpag, ox, oy, x, y, xs, ys, tx, ty, rw, rh, col, a));
    nxAfterSync(nx, r);
}
static NX_M0B_COLD void nxDrawSurface(Renderer* r, int32_t id, int32_t sl, int32_t st, int32_t sw, int32_t sh,
                                      float x, float y, float xs, float ys, float ang, uint32_t col, float a) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 5);
    nx->prevTc.drawSurface(r, id, sl, st, sw, sh, x, y, xs, ys, ang, col, a);
    NX_LOGICAL_MIRROR(nx, r, nx->inner->drawSurface(r, id, sl, st, sw, sh, x, y, xs, ys, ang, col, a));
    nxAfterSync(nx, r);
}
static NX_M0B_COLD void nxDrawSurfaceColor(Renderer* r, int32_t id, int32_t sl, int32_t st, int32_t sw, int32_t sh,
                                           float x, float y, float xs, float ys, float ang,
                                           uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4, float a) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 5);
    nx->prevTc.drawSurfaceColor(r, id, sl, st, sw, sh, x, y, xs, ys, ang, c1, c2, c3, c4, a);
    NX_LOGICAL_MIRROR(nx, r, nx->inner->drawSurfaceColor(r, id, sl, st, sw, sh, x, y, xs, ys, ang, c1, c2, c3, c4, a));
    nxAfterSync(nx, r);
}
static NX_M0B_COLD void nxDrawSurfaceTiled(Renderer* r, int32_t id, float x, float y, float xs, float ys,
                                           float rw, float rh, uint32_t col, float a) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 5);
    nx->prevTc.drawSurfaceTiled(r, id, x, y, xs, ys, rw, rh, col, a);
    NX_LOGICAL_MIRROR(nx, r, nx->inner->drawSurfaceTiled(r, id, x, y, xs, ys, rw, rh, col, a));
    nxAfterSync(nx, r);
}
static NX_M0B_COLD void nxDrawTiledPart(Renderer* r, int32_t tpag, int32_t sx, int32_t sy, int32_t sw, int32_t sh,
                                        float dx, float dy, float dw, float dh, uint32_t col, float a) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 7);
    nx->prevTc.drawTiledPart(r, tpag, sx, sy, sw, sh, dx, dy, dw, dh, col, a);
    NX_LOGICAL_MIRROR(nx, r, nx->inner->drawTiledPart(r, tpag, sx, sy, sw, sh, dx, dy, dw, dh, col, a));
    nxAfterSync(nx, r);
}
static NX_M0B_COLD int32_t nxCreateSpriteFromSurface(Renderer* r, int32_t id, int32_t x, int32_t y, int32_t w, int32_t h,
                                                     bool rb, bool sm, int32_t xo, int32_t yo) {
    NxState* nx = nxState;
    if (nx->rbFrame != 0u && id == r->runner->applicationSurfaceId && !nx->inFlush) {
        if (nx->logicalArmed == 0u) {
            nx->rbFaults++;
            nxRbFailClosed(nx, r, m0bState, m0bTc, NX_REPLAY_UNREADY);
            return -1;
        }
        if (__builtin_expect(nxReadbackMode == NX_RB_FORCED && nx->rbForcedDone == 0u, 0)) {
            nx->rbForcedDone = 1u;
            nxLogicalMirrorFail(nx, NX_REPLAY_FORCED);
        }
        nxFlushNowEx(nx, true, NX_WHY_SURF, true);
        uint32_t why = nx->logicalFault;
        if (why == NX_REPLAY_OK && (nx->grpOpen != 0u || m0bGr.open)) why = NX_REPLAY_UNREADY;
        if (why == NX_REPLAY_OK && nx->logicalCleared == 0u) why = NX_REPLAY_UNREADY;
        if (why == NX_REPLAY_OK && nx->logicalMaterialized == 0u) why = NX_REPLAY_TARGET;
        int32_t sprite = -1;
        NxCapturedSprite cap;
        memset(&cap, 0, sizeof(cap));
        if (why == NX_REPLAY_OK) {
            sprite = CtrNeonX_logicalCopySprite(r, x, y, w, h, rb, sm, xo, yo, &cap, &why);
        }
        if (sprite < 0 || why != NX_REPLAY_OK) {
            nx->rbFaults++;
            nxRbFailClosed(nx, r, m0bState, m0bTc, why != NX_REPLAY_OK ? why : NX_REPLAY_COPY_UNPROVED);
            return -1;
        }
        nx->rbReads++;
        nxRecordCaptured(nx, &cap);
        nxAfterSync(nx, r);
        return sprite;
    }
    nxFlushNow(nx, true, 5);
    int32_t got = nx->prevTc.createSpriteFromSurface(r, id, x, y, w, h, rb, sm, xo, yo);
    nxAfterSync(nx, r);
    return got;
}
static NX_M0B_COLD void nxSurfaceCopy(Renderer* r, int32_t dst, int32_t dx, int32_t dy, int32_t src,
                                      int32_t sx, int32_t sy, int32_t sw, int32_t sh, bool part) {
    NxState* nx = nxState;
    if (nx->rbFrame != 0u && src == r->runner->applicationSurfaceId && !nx->inFlush) {
        if (nx->logicalArmed == 0u) {
            nx->rbFaults++;
            nxRbFailClosed(nx, r, m0bState, m0bTc, NX_REPLAY_UNREADY);
            return;
        }
        if (__builtin_expect(nxReadbackMode == NX_RB_FORCED && nx->rbForcedDone == 0u, 0)) {
            nx->rbForcedDone = 1u;
            nxLogicalMirrorFail(nx, NX_REPLAY_FORCED);
        }
        nxFlushNowEx(nx, true, NX_WHY_SURF, true);
        int32_t cidx = nxFindCapturedBySurface(nx, dst);
        if (cidx >= 0) nxDropCapturedAt(nx, cidx);
        uint32_t why = nx->logicalFault;
        if (why == NX_REPLAY_OK && (nx->grpOpen != 0u || m0bGr.open)) why = NX_REPLAY_UNREADY;
        if (why == NX_REPLAY_OK && nx->logicalCleared == 0u) why = NX_REPLAY_UNREADY;
        if (why == NX_REPLAY_OK && nx->logicalMaterialized == 0u) why = NX_REPLAY_TARGET;
        bool ok = false;
        if (why == NX_REPLAY_OK) {
            ok = CtrNeonX_logicalSurfaceCopy(r, dst, dx, dy, sx, sy, sw, sh, part, &why);
        }
        if (!ok || why != NX_REPLAY_OK) {
            nx->rbFaults++;
            nxRbFailClosed(nx, r, m0bState, m0bTc, why != NX_REPLAY_OK ? why : NX_REPLAY_COPY_UNPROVED);
            return;
        }
        nx->rbReads++;
        nxAfterSync(nx, r);
        return;
    }
    nxFlushNow(nx, true, 5);
    if (nx->capturedN != 0u) {
        int32_t cidx = nxFindCapturedBySurface(nx, dst);
        if (cidx >= 0) nxDropCapturedAt(nx, cidx);
    }
    nx->prevTc.surfaceCopy(r, dst, dx, dy, src, sx, sy, sw, sh, part); nxAfterSync(nx, r);
}
static NX_M0B_COLD bool nxSurfaceGetPixels(Renderer* r, int32_t id, uint8_t* out) {
    nxFlushNow(nxState, true, 5);
    bool got = nxState->prevTc.surfaceGetPixels(r, id, out);
    nxAfterSync(nxState, r);
    return got;
}
static NX_M0B_COLD void nxFlushV(Renderer* r) {
    nxFlushNow(nxState, true, 7);
    nxState->prevTc.flush(r); nxAfterSync(nxState, r);
}
static NX_M0B_COLD bool nxSetRenderTarget(Renderer* r, int32_t id, bool implicitApp) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 5);
    bool ok = nx->prevTc.setRenderTarget(r, id, implicitApp);
    // A bind can change the projection without entering nxApplyProjection. A failed request is not a bind.
    if (nx->entryOn && ok) nx->entryCullOk = 0u;
    nxAfterSync(nx, r); // (the target actually bound now, whatever the call answered)
    return ok;
}
static NX_M0B_COLD const float* nhEntryResolveCullBox(NxState* nx, Renderer* r, const Instance* owner) {
    const M0b* m = m0bState;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    if (m == nullptr || vm == nullptr || owner == nullptr || m->excOn) return nx->entryCull;
    uint16_t obj = 0u;
    if (vm->currentEventType != EVENT_DRAW || vm->currentEventSubtype == 64 ||
        vm->currentEventSubtype == 74 || vm->currentEventSubtype == 75 ||
        !m0bTcFastObj(m, vm, owner, &obj)) {
        return nx->entryCull;
    }
    uint32_t slot = (uint32_t) obj & 31u;
    if (__builtin_expect(nx->entryCullCache[slot].seq == nx->entryCullSeq &&
                         nx->entryCullCache[slot].obj == obj, 1)) {
        return nx->entryCullCache[slot].box;
    }
    const ComposeFrame* f = &m->frame;
    ComposeSite sPrim = { (uint16_t) obj, COMPOSE_EVENT_DRAW, COMPOSE_CALL_PRIMITIVE, -1 };
    ComposeSite sText = { (uint16_t) obj, COMPOSE_EVENT_DRAW, COMPOSE_CALL_TEXT, -1 };
    uint32_t fl0 = 0u, fl1 = 0u;
    uint32_t p0 = Compose_specPlace(f, &sPrim, nullptr, &fl0);
    uint32_t p1 = Compose_specPlace(f, &sText, nullptr, &fl1);
    const uint32_t needFlags = COMPOSE_PLACE_KEYWIDE | COMPOSE_PLACE_OBJWIDE;
    const uint32_t badFlags = COMPOSE_PLACE_NEEDS | COMPOSE_PLACE_STAY | COMPOSE_PLACE_DYNAMIC | COMPOSE_PLACE_OFFERS;
    float bx[4];
    if (p0 < f->placementCount && p1 < f->placementCount &&
        (fl0 & badFlags) == 0u && (fl1 & badFlags) == 0u &&
        (fl0 & needFlags) == needFlags && (fl1 & needFlags) == needFlags &&
        COMPOSE_PLACE_EXTEND(fl0) == 0u && COMPOSE_PLACE_EXTEND(fl1) == 0u &&
        nx->entryPlaceOk[p0] != 0u && nx->entryPlaceOk[p1] != 0u) {
        const float* b0 = nx->entryPlaceBox[p0];
        const float* b1 = nx->entryPlaceBox[p1];
        bx[0] = b0[0] < b1[0] ? b0[0] : b1[0];
        bx[1] = b0[1] < b1[1] ? b0[1] : b1[1];
        bx[2] = b0[2] > b1[2] ? b0[2] : b1[2];
        bx[3] = b0[3] > b1[3] ? b0[3] : b1[3];
    } else {
        memcpy(bx, nx->entryCull, sizeof(bx));
    }
    nx->entryCullCache[slot].seq = nx->entryCullSeq;
    nx->entryCullCache[slot].obj = obj;
    memcpy(nx->entryCullCache[slot].box, bx, sizeof(bx));
    return nx->entryCullCache[slot].box;
}

static NX_M0B_CODE bool nxRectOutsideView(Renderer* r, float x0, float y0, float x1, float y1) {
    NxState* nx = nxState;
    if (__builtin_expect(nx->entryOn != 0u && nx->entryCullOk != 0u && nx->inView != 0u &&
                         nx->onApp != 0u && nx->inFlush == 0u && nx->curState.plainWorld, 0)) {
        nx->entryStats.cullOpp++;
        const Instance* owner = nxOwner(r);
        const float* cb = owner != nullptr && m0bTc->pair.drawHookOn ? nhEntryResolveCullBox(nx, r, owner) : nx->entryCull;
        float loX = x0 < x1 ? x0 : x1, hiX = x0 < x1 ? x1 : x0;
        float loY = y0 < y1 ? y0 : y1, hiY = y0 < y1 ? y1 : y0;
        if (hiX <= cb[0] || loX >= cb[2] || hiY <= cb[1] || loY >= cb[3]) {
            nx->entryStats.cullDrop++;
            return true;
        }
        nx->entryStats.cullKeep++;
    }
    return nx->prevTc.rectOutsideView(r, x0, y0, x1, y1);
}
static NX_M0B_COLD void nxBeginView(Renderer* r, int32_t vx, int32_t vy, int32_t vw, int32_t vh,
                                    int32_t px, int32_t py, int32_t pw, int32_t ph, float ang) {
    NxState* nx = nxState;
    nxFlushNow(nx, false, 0);
    nx->prevTc.beginView(r, vx, vy, vw, vh, px, py, pw, ph, ang);
    // The view remains eligible while stock holds the draw path or the prepared App target is not bound.
    // A later stock draw or target change can return it to the recorder (nxAfterSync).
    nx->inView = (nx->active && r->runner != nullptr && r->runner->viewCurrent == 0) ? 1u : 0u;
    nx->entryCullOk = 0u;
    uint32_t g100Color = 0u;
#if defined(ENABLE_WAD16)
    if (r->runner != nullptr && r->runner->viewCurrent == 0) {
        nx->beganPrimary = 1;
        uint32_t color = nx->omegaClearColor;
        nx->omegaClearColor = 0u;
        if (color != 0u && nxG100Room(m0bState)) {
            g100Color = color; // (recorded below as the view's first command, once the recorder owns the view)
        } else if (nx->inView && color != 0u && CtrNeonX_replayReady(r)) {
            // Use the composer's actual Bottom clear piece and its stock emitter, even without a Bottom camera: drawn
            // here once, before anything of the view is recorded (nothing pending: the drain above), under the
            // clear's state; then the state the view began with again, whatever the emitter left.
            NxGpuState began, cur;
            CtrNeonX_captureState(r, &began);
            cur = began;
            CtrNeonX_applyState(r, nx->inner, &cur, &nx->omegaState);
            const ComposeSite site = { .object = COMPOSE_NO_OBJECT, .event = COMPOSE_EVENT_OTHER, .call = COMPOSE_CALL_CLEAR, .asset = -1 };
            const ComposeOperands op = { 0 };
            const ComposeTarget target = { .kind = COMPOSE_TARGET_APPLICATION };
            M0b* m = m0bState;
            M0bDraw draw = { 0 };
            Compose_resolve(&m->frame, &site, 0, &op, &target, &m->cls, nx->omegaClearSeq, &draw.res);
            if (draw.res.clears) m0bOmegaClear(r, &draw, color);
            CtrNeonX_captureState(r, &cur);
            CtrNeonX_applyState(r, nx->inner, &cur, &began);
        }
    }
#endif
    if (nx->inView) {
        nxAfterSync(nx, r);
        // G100's leading clear colour: the whole Bottom panel, the view's first command (before any actor), where the
        // recorder owns the view and the Bottom is an App panel; elsewhere the stock Bottom stays.
        int16_t g100Clip[4];
        if (g100Color != 0u && nx->onApp && nx->botMask != 0 && nx->cmdN < NX_MAX_CMDS &&
            CtrNeonX_panelClip(r, COMPOSE_PANEL_BOTTOM, g100Clip))
            nxRecordPanelFill(nx, (uint8_t) (1u << COMPOSE_PANEL_BOTTOM), g100Color, 1.0f);
        if (__builtin_expect(nx->entryOn != 0u && nx->entryCullReady != 0u && nx->onApp != 0u, 0)) {
            const ComposeFrame* f = &m0bState->frame;
            if (ang == 0.0f && vw > 0 && vh > 0 && nx->curState.plainWorld &&
                fabsf((float) vx - f->viewX) <= 0.5f && fabsf((float) vy - f->viewY) <= 0.5f &&
                fabsf((float) (vx + vw) - f->viewR) <= 0.5f && fabsf((float) (vy + vh) - f->viewB) <= 0.5f) {
                nx->entryCullOk = 1u;
            } else {
                nx->entryStats.cullRefuse++;
                nx->entryStats.cullRefWhy |= 8u;
            }
        }
        NxProf* prof = nx->prof;
        if (__builtin_expect(prof != nullptr, 0)) {
            uint64_t now = svcGetSystemTick();
            if (prof->tBeginFrame != 0) prof->sumPreView += now - prof->tBeginFrame;
            prof->tBeginView = now;
            prof->fRecHit = prof->fRecMiss = prof->fSync = prof->fStrips = prof->fKick = prof->fReplay = 0;
            prof->fCmds = prof->fSyncs = prof->fMisses = prof->fStripFalls = 0;
            if (prof->pmuActive == 1) {
                prof->viewStartCyc = nhPmuRead(PERFCOUNTERREG_CORE_CYCLE_COUNTER);
                prof->viewStartEv0 = nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_0);
                prof->viewStartEv1 = nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_1);
            }
        }
    }
}
static NX_M0B_COLD void nxEndView(Renderer* r) {
    NxState* nx = nxState;
    bool wasInView = nx->inView != 0;
    if (wasInView) {
        nx->logicalArmed = 0u;
        nxFlushNowEx(nx, false, 0, false);
        nx->inView = 0;
        nx->entryCullOk = 0u;
        nx->tileRunOpen = 0u;
        NxProf* prof = nx->prof;
        if (__builtin_expect(prof != nullptr && prof->tBeginView != 0, 0)) {
            uint64_t now = svcGetSystemTick();
            uint64_t vt = now - prof->tBeginView;
            prof->tEndView = now;
            prof->sumView += vt;
            prof->frames++;
            if (prof->pmuActive == 1) {
                prof->sumViewCyc += (uint32_t) (nhPmuRead(PERFCOUNTERREG_CORE_CYCLE_COUNTER) - prof->viewStartCyc);
                prof->sumViewEv0 += (uint32_t) (nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_0) - prof->viewStartEv0);
                prof->sumViewEv1 += (uint32_t) (nhPmuRead(PERFCOUNTERREG_CORE_COUNT_REG_1) - prof->viewStartEv1);
            }
            uint32_t v32 = vt > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t) vt;
            if (v32 > prof->worst.tView) {
                prof->worst.gameFrame = r->runner != nullptr ? r->runner->frameCount : -1;
                prof->worst.tView = v32;
                prof->worst.tRecHit = (uint32_t) prof->fRecHit;
                prof->worst.tRecMiss = (uint32_t) prof->fRecMiss;
                prof->worst.tSync = (uint32_t) prof->fSync;
                prof->worst.tStrips = (uint32_t) prof->fStrips;
                prof->worst.tKick = (uint32_t) prof->fKick;
                prof->worst.tReplay = (uint32_t) prof->fReplay;
                prof->worst.cmds = (uint16_t) prof->fCmds;
                prof->worst.syncs = (uint16_t) prof->fSyncs;
                prof->worst.misses = (uint16_t) prof->fMisses;
                prof->worst.stripFalls = (uint16_t) prof->fStripFalls;
            }
            if (vt > (uint64_t) (20.0 * CPU_TICKS_PER_MSEC) && prof->spikeN < NH_PROF_SPIKES) {
                NhSpikeRec* sr = &prof->spikes[prof->spikeN++];
                sr->gameFrame = r->runner != nullptr ? r->runner->frameCount : -1;
                sr->tView = v32;
                sr->tRecHit = (uint32_t) prof->fRecHit;
                sr->tRecMiss = (uint32_t) prof->fRecMiss;
                sr->tSync = (uint32_t) prof->fSync;
                sr->tStrips = (uint32_t) prof->fStrips;
                sr->tKick = (uint32_t) prof->fKick;
                sr->tReplay = (uint32_t) prof->fReplay;
                sr->cmds = (uint16_t) prof->fCmds;
                sr->syncs = (uint16_t) prof->fSyncs;
                sr->misses = (uint16_t) prof->fMisses;
                sr->stripFalls = (uint16_t) prof->fStripFalls;
            }
        }
    }
    nx->prevTc.endView(r);
}
static NX_M0B_COLD void nxApplyProjection(Renderer* r, const Matrix4f* vm, const Matrix4f* pm) {
    nxState->entryCullOk = 0u;
    nxState->tileRunOpen = 0u;
    nxFlushNow(nxState, true, 0);
    nxState->prevTc.applyProjection(r, vm, pm); nxAfterSync(nxState, r);
}
static NX_M0B_COLD void nxGpuSetShader(Renderer* r, int32_t sh) {
    nxFlushNow(nxState, true, 0);
    nxState->prevTc.gpuSetShader(r, sh); nxAfterSync(nxState, r);
}
static NX_M0B_COLD void nxGpuResetShader(Renderer* r) {
    nxFlushNow(nxState, true, 0);
    nxState->prevTc.gpuResetShader(r); nxAfterSync(nxState, r);
}

// Barriers for entries that change what a recorded draw reads, or where it lands, without drawing through the
// cameras (M3): the texture stage and palette, a shader's uniforms, a sprite's or surface's storage, a surface's
// pixels or size. The work recorded so far is drawn first, under what it was recorded under; then the call.
static NX_M0B_COLD void nxTextureSetStage(Renderer* r, int32_t slot, uint32_t tex) {
    nxFlushNow(nxState, true, 0);
    nxState->prevTc.textureSetStage(r, slot, tex); nxAfterSync(nxState, r);
}
static NX_M0B_COLD void nxShaderSetUniformF(Renderer* r, int32_t h, int32_t n, float v1, float v2, float v3, float v4) {
    nxFlushNow(nxState, true, 0);
    nxState->prevTc.shaderSetUniformF(r, h, n, v1, v2, v3, v4); nxAfterSync(nxState, r);
}
static NX_M0B_COLD void nxShaderSetUniformFArray(Renderer* r, int32_t h, float* v, uint32_t n) {
    nxFlushNow(nxState, true, 0);
    nxState->prevTc.shaderSetUniformFArray(r, h, v, n); nxAfterSync(nxState, r);
}
static NX_M0B_COLD void nxShaderSetUniformI(Renderer* r, int32_t h, int32_t n, int32_t v1, int32_t v2, int32_t v3, int32_t v4) {
    nxFlushNow(nxState, true, 0);
    nxState->prevTc.shaderSetUniformI(r, h, n, v1, v2, v3, v4); nxAfterSync(nxState, r);
}
// (Fork A: a sprite or surface a Slice-2 read captured this frame is dropped with its storage, after the drain.)
static NX_M0B_COLD void nxDeleteSprite(Renderer* r, int32_t sprite) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 5);
    if (__builtin_expect(nx->capturedN != 0u, 0)) {
        int32_t idx = nxFindCapturedBySprite(nx, sprite);
        if (idx >= 0) nxDropCapturedAt(nx, idx);
    }
    nx->prevTc.deleteSprite(r, sprite); nxAfterSync(nx, r);
}
static NX_M0B_COLD bool nxSurfaceResize(Renderer* r, int32_t id, int32_t w, int32_t h) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 5);
    bool changed = __builtin_expect(nx->capturedN != 0u, 0) &&
                   (nx->prevTc.getSurfaceWidth(r, id) != (float) w || nx->prevTc.getSurfaceHeight(r, id) != (float) h);
    bool ok = nx->prevTc.surfaceResize(r, id, w, h);
    if (ok && changed) {
        for (uint32_t i = nx->capturedN; i > 0u; i--) {
            if (nx->captured[i - 1u].surfaceId == id) nxDropCapturedAt(nx, (int32_t) (i - 1u));
        }
    }
    nxAfterSync(nx, r);
    return ok;
}
static NX_M0B_COLD void nxSurfaceFree(Renderer* r, int32_t id) {
    NxState* nx = nxState;
    nxFlushNow(nx, true, 5);
    if (__builtin_expect(nx->capturedN != 0u, 0)) {
        int32_t idx = nxFindCapturedBySurface(nx, id);
        if (idx >= 0) nxDropCapturedAt(nx, idx);
    }
    nx->prevTc.surfaceFree(r, id); nxAfterSync(nx, r);
}
static NX_M0B_COLD bool nxSurfaceSetPixels(Renderer* r, int32_t id, const uint8_t* rgba) {
    nxFlushNow(nxState, true, 5);
    bool ok = nxState->prevTc.surfaceSetPixels(r, id, rgba);
    nxAfterSync(nxState, r);
    return ok;
}
static NX_M0B_COLD void nxSurfaceUploadPixels(Renderer* r, int32_t id, int32_t w, int32_t h, const uint8_t* rgba) {
    nxFlushNow(nxState, true, 5);
    nxState->prevTc.surfaceUploadPixels(r, id, w, h, rgba); nxAfterSync(nxState, r);
}

// ---[ Recorded GPU state setters & shadow getters (in .text.neonx_cold) ]---
static NX_M0B_COLD void nxGpuSetBlendMode(Renderer* r, int32_t mode) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetBlendMode(r, mode); return; }
    if (nx->curState.blendMode == mode) return;
    nhEnsureNotGroup(nx, m0bState);
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetBlendMode(r, mode); return; }
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_BLEND_MODE; c->tpag = mode;
    nxBlendCommand(&nx->curState, c);
    r->blendFactors = nx->curState.blendFactors;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxGpuSetBlendModeExt(Renderer* r, int32_t sf, int32_t df, int32_t sfa, int32_t dfa) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetBlendModeExt(r, sf, df, sfa, dfa); return; }
    const BlendFactors f = { sf, df, sfa, dfa };
    if (nx->curState.blendMode == bm_complex && memcmp(&f, &nx->curState.blendFactors, sizeof(f)) == 0) return;
    nhEnsureNotGroup(nx, m0bState);
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetBlendModeExt(r, sf, df, sfa, dfa); return; }
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_BLEND_EXT; c->tpag = sf; c->color = (uint32_t) df; c->u0 = (uint32_t) sfa; c->u1 = (uint32_t) dfa;
    nxBlendCommand(&nx->curState, c);
    r->blendFactors = nx->curState.blendFactors;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxGpuSetBlendEnable(Renderer* r, bool en) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetBlendEnable(r, en); return; }
    if (nx->curState.blendEnable == en) return;
    nhEnsureNotGroup(nx, m0bState);
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetBlendEnable(r, en); return; }
    nx->curState.blendEnable = en;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_BLEND_ENABLE; c->flags = en ? 1u : 0u;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxGpuSetTexFilter(Renderer* r, bool en) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetTexFilter(r, en); return; }
    if (nx->curState.texFilter == en) return;
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetTexFilter(r, en); return; }
    nx->curState.texFilter = en;
    r->texFilter = en;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_TEX_FILTER; c->flags = en ? 1u : 0u;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxGpuSetAlphaTestEnable(Renderer* r, bool en) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetAlphaTestEnable(r, en); return; }
    if (nx->curState.alphaTestEnable == en) return;
    nhEnsureNotGroup(nx, m0bState);
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetAlphaTestEnable(r, en); return; }
    nx->curState.alphaTestEnable = en;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_ALPHA_TEST; c->flags = en ? 1u : 0u;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxGpuSetAlphaTestRef(Renderer* r, uint8_t ref) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetAlphaTestRef(r, ref); return; }
    if (nx->curState.alphaTestRef == ref) return;
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetAlphaTestRef(r, ref); return; }
    nx->curState.alphaTestRef = ref;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_ALPHA_REF; c->flags = ref;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxGpuSetColorWriteEnable(Renderer* r, bool cr, bool cg, bool cb, bool ca) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetColorWriteEnable(r, cr, cg, cb, ca); return; }
    uint8_t mask = (uint8_t) ((cr ? 1u : 0u) | (cg ? 2u : 0u) | (cb ? 4u : 0u) | (ca ? 8u : 0u));
    if (nx->curState.colorWriteMask == mask) return;
    nhEnsureNotGroup(nx, m0bState);
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetColorWriteEnable(r, cr, cg, cb, ca); return; }
    nx->curState.colorWriteMask = mask;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_COLOR_WRITE; c->flags = mask;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxGpuSetFog(Renderer* r, bool en, uint32_t col) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.gpuSetFog(r, en, col); return; }
    if (nx->curState.fogEnable == en && (!en || nx->curState.fogColor == col)) return;
    nhEnsureNotGroup(nx, m0bState);
    if (!nxMakeRoom(nx, 1, 0, 0)) { nx->prevTc.gpuSetFog(r, en, col); return; }
    nx->curState.fogEnable = en;
    nx->curState.fogColor = col;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_FOG; c->flags = en ? 1u : 0u; c->color = col;
    nxBucketPush(nx, ci, c->op, 0, 0);
}
static NX_M0B_COLD void nxSetMatrix(Renderer* r, int32_t mt, Matrix4f mat) {
    NxState* nx = nxState;
    if (!nx->inView || !nx->onApp || nx->inFlush) { nx->prevTc.setMatrix(r, mt, mat); return; }
    if (mt == MATRIX_WORLD) {
        if (memcmp(nx->curState.world.m, mat.m, 64) == 0) return;
        nx->entryCullOk = 0u;
        nhEnsureNotGroup(nx, m0bState);
        if (!nxMakeRoom(nx, 1, 16, 0)) { nx->prevTc.setMatrix(r, mt, mat); return; }
        nx->curState.world = mat;
        nx->curState.plainWorld = CtrNeonX_isPlainMatrix(mat.m);
        if (!nx->curState.plainWorld) nx->tileRunOpen = 0u;
        r->gmlMatrices[MATRIX_WORLD] = mat;
        uint32_t ao = nx->auxN;
        memcpy(&nx->aux[ao], mat.m, 64);
        nx->auxN = ao + 16u;
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        c->op = NX_OP_MATRIX; c->tpag = mt; c->u0 = ao;
        nxBucketPush(nx, ci, c->op, 0, 0);
        return;
    }
    nx->entryCullOk = 0u;
    nxFlushNow(nx, true, 0);
    nx->prevTc.setMatrix(r, mt, mat); nxAfterSync(nx, r);
}
static NX_M0B_COLD int32_t nxGpuGetBlendMode(Renderer* r) {
    NxState* nx = nxState;
    return (nx->inView && nx->onApp && !nx->inFlush) ? nx->curState.blendMode : nx->prevTc.gpuGetBlendMode(r);
}
static NX_M0B_COLD BlendFactors nxGpuGetBlendFactors(Renderer* r) {
    NxState* nx = nxState;
    return (nx->inView && nx->onApp && !nx->inFlush) ? nx->curState.blendFactors : nx->prevTc.gpuGetBlendFactors(r);
}
static NX_M0B_COLD bool nxGpuGetBlendEnable(Renderer* r) {
    NxState* nx = nxState;
    return (nx->inView && nx->onApp && !nx->inFlush) ? nx->curState.blendEnable : nx->prevTc.gpuGetBlendEnable(r);
}
static NX_M0B_COLD bool nxGpuGetAlphaTestEnable(Renderer* r) {
    NxState* nx = nxState;
    return (nx->inView && nx->onApp && !nx->inFlush) ? nx->curState.alphaTestEnable : nx->prevTc.gpuGetAlphaTestEnable(r);
}
static NX_M0B_COLD void nxGpuGetColorWriteEnable(Renderer* r, bool* cr, bool* cg, bool* cb, bool* ca) {
    NxState* nx = nxState;
    if (nx->inView && nx->onApp && !nx->inFlush) {
        uint8_t m = nx->curState.colorWriteMask;
        *cr = (m & 1u) != 0; *cg = (m & 2u) != 0; *cb = (m & 4u) != 0; *ca = (m & 8u) != 0;
        return;
    }
    nx->prevTc.gpuGetColorWriteEnable(r, cr, cg, cb, ca);
}

// ---[ Runner batch hooks (CtrUtk_plainBatch, CtrUtk_plainAt, CtrM0b_strips) ]---
#if defined(CTRPORT_TARGET_O3DS)
// A refused run's suffixes (Old). utkRunBatch gathers a plain run (up to its UTK_BATCH) and
// nxTryBatch walks every position's admission (nxAdmitS) before it reads the rule; a V3 resolver row (NX_OR_RES_ROW)
// takes no batch command, so the call is refused. The runner then draws the first position alone (utkRunDraw ->
// nxTryRunAt -> nxDrawSprite, the ordinary record), gathers the rest again and offers it again: a refused run of n is
// walked n + (n - 1) + ... + 1 times. nxRefusedRun is the last walk that ended at that refusal with every position
// admitted through the smalltext -> boxedge -> pixgrid chain. It keeps the run's draw, owner and rule generation,
// slice and terminal entry, plus scalar identities for the live list and its instances (neither must stay allocated).
// A later call in the same frame whose positions are a proper suffix of it,
// with the cameras' own entry, drawHookOn on and its first position's rule still that generation's RES_ROW, is refused
// by the walk whatever its admissions answer (the checks above the walk are made as before), and the walk would change
// nothing: with the slice, the entry and the chain as latched no NX_TERM_USE drains or moves term.s and the terminal
// never says unknown (unkEntry); the Magic, name and bone reads only read (the latched walk filled their memos for this
// object and item), and the two caches nxAdmitS fills (admitItem, the terminal slot) already hold what it would write
// (checked). Such a call is answered 0 unwalked, and its positions are then drawn one by one exactly as before.
// Anything else walks as before and may latch afresh. (Only the lab's r8TermHit count sees the difference.)
enum { NX_RR_MAX = 64 }; // (runner.c's UTK_BATCH: a longer call is never latched)
typedef struct { int32_t tpag; float f[5], alpha; uint32_t color; } NxRunDraw;
static struct {
    uintptr_t listId;
    uint32_t instanceId[NX_RR_MAX];
    int32_t at[NX_RR_MAX];
    int32_t n, hint;   // hint: where the runner's next suffix starts
    NxRunDraw draw;
    uint32_t frame, sliceGen, rgen;
    uint16_t own, obj;
    bool on;
    NxSpriteFn term;
} nxRefusedRun __attribute__((section(".bss.neonx")));

// The cache proof is for this live chain only. Follow each saved table only once its hook is in the chain.
NX_M0B_INL NxSpriteFn nxRefusedRunEntry(const NxState* nx) {
    NxSpriteFn head = nx->inner->drawSprite;
    if ((head != CtrSmartcompact_drawSprite && head != CtrSc_stDraw) ||
        CtrSc_stPrev == nullptr || CtrSc_stPrev->drawSprite != CtrSc_boxedgeDraw ||
        CtrSc_boxedgeSaved != CtrSc_pixgridDraw || CtrSc_pixgridInner == nullptr)
        return nullptr;
    NxSpriteFn e = CtrSc_pixgridInner->drawSprite;
    return CtrNeonX_fbrWatch != nullptr && (const void*) e == CtrNeonX_fbrWatch ? *CtrNeonX_fbrSaved : e;
}

// nxTryBatch's ask before the owners' walk, for the runner's gathered batches alone: true when the latch covers the call
// (it is refused, and its walk would change nothing), which is then answered 0 unwalked.
static NX_M0B_COLD bool nxRefusedRunCovers(const NxState* nx, const Renderer* r, const Drawable* list, const int32_t* at,
                                           int32_t n, int32_t tpag, const float* f, uint32_t color, float alpha) {
    if (!nxRefusedRun.on || (uint32_t) r->runner->frameCount != nxRefusedRun.frame ||
        nx->sliceGen != nxRefusedRun.sliceGen || (uintptr_t) list != nxRefusedRun.listId)
        return false;
    // A proper suffix: its first position a later one of the latch's (the runner's next is the hint), its end the latch's.
    int32_t j = nxRefusedRun.hint;
    if (j < 1 || j >= nxRefusedRun.n || nxRefusedRun.at[j] != at[0])
        for (j = 1; j < nxRefusedRun.n && nxRefusedRun.at[j] != at[0]; j++) {}
    if (j >= nxRefusedRun.n || n != nxRefusedRun.n - j) return false;
    const NxRunDraw* draw = &nxRefusedRun.draw;
    if (tpag != draw->tpag || color != draw->color || memcmp(f, draw->f, sizeof draw->f) != 0 ||
        memcmp(&alpha, &draw->alpha, sizeof alpha) != 0 || nx->prevTc.drawSprite != NX_CAM_SPRITE)
        return false;
    const Instance* first = list[at[0]].instance;
    const uint32_t own = (uint32_t) first->objectIndex, res = m0bRuleSiteOf(first->siteObject, own);
    if (m0bTc->pair.drawHookOn == 0 || own != nxRefusedRun.own || res != nxRefusedRun.obj || (CtrNeonX_mask & NX_OBJ_PERSIST) == 0u ||
        nx->objGen[res] != nxRefusedRun.rgen || nxActiveRuleGen(nx) != nxRefusedRun.rgen ||
        nx->objRule[res].kind != NX_OR_RES_ROW)
        return false;
    if (nx->term.s != nxRefusedRun.term ||
        nxRefusedRunEntry(nx) != nxRefusedRun.term)
        return false;
    for (int32_t q = 0; q < n; q++)
        if (at[q] != nxRefusedRun.at[j + q] || list[at[q]].instance->instanceId != nxRefusedRun.instanceId[j + q]) return false;
    // For this live chain the two cache fills, under nxAdmitS's own conditions, are already present.
    const bool r8 = (CtrAsr_spikeOff & NH_R8_REC_FAST) == 0u;
    if (r8 && nx->sliceGen != 0u) {
        const NhAdmitItemSlot* as = &nx->admitItem[(uint32_t) tpag & 63u];
        if (as->genSoul != ((nx->sliceGen << 1) | (CtrSc_stSoulOn ? 1u : 0u)) || as->item != tpag) return false;
    }
    const NxTermFastCtx* tfc = nx->termFast;
    if (r8 && tfc != nullptr && r->runner->vmContext != nullptr && r->runner->vmContext->currentEventType == EVENT_DRAW &&
        *tfc->inFramePtr) {
        const NxTermFastSlot* ts = &tfc->slots[((own * 31u) ^ (uint32_t) tpag) & 63u];
        const uint32_t sr = ((uint32_t) (*tfc->boundSurfPtr) & 0xFFFFu) | ((uint32_t) r->runner->currentRoomIndex << 16);
        if (ts->entry != (const void*) nxRefusedRun.term || ts->frame != *tfc->framePtr || ts->surfRoom != sr || ts->obj != (int32_t) own ||
            ts->item != tpag)
            return false;
    }
    nxRefusedRun.hint = j + 1;
    return true;
}

// nxTryBatch's end after its walk (drawHookOn on, every position admitted with one alpha and one site, no rule taken):
// the active generation's RES_ROW refusal of the cameras' own entry latches the walk.
static NX_M0B_COLD void nxRefusedRunLatch(const NxState* nx, const Renderer* r, const Drawable* list, const int32_t* at,
                                          int32_t n, uint16_t obj, uint32_t rgen, int32_t tpag, const float* f,
                                          uint32_t color, float alpha) {
    nxRefusedRun.on = false;
    if (n < 2 || n > NX_RR_MAX || nx->prevTc.drawSprite != NX_CAM_SPRITE || (CtrNeonX_mask & NX_OBJ_PERSIST) == 0u ||
        nx->objGen[obj] != rgen || nx->objRule[obj].kind != NX_OR_RES_ROW ||
        nx->term.s == nullptr || nxRefusedRunEntry(nx) != nx->term.s)
        return;
    nxRefusedRun.listId = (uintptr_t) list;
    for (int32_t q = 0; q < n; q++) nxRefusedRun.at[q] = at[q], nxRefusedRun.instanceId[q] = list[at[q]].instance->instanceId;
    nxRefusedRun.n = n, nxRefusedRun.hint = 1;
    nxRefusedRun.draw.tpag = tpag, nxRefusedRun.draw.color = color, nxRefusedRun.draw.alpha = alpha;
    memcpy(nxRefusedRun.draw.f, f, sizeof nxRefusedRun.draw.f);
    nxRefusedRun.frame = (uint32_t) r->runner->frameCount;
    nxRefusedRun.sliceGen = nx->sliceGen, nxRefusedRun.rgen = rgen, nxRefusedRun.obj = obj;
    nxRefusedRun.own = (uint16_t) list[at[0]].instance->objectIndex;
    nxRefusedRun.term = nx->term.s;
    nxRefusedRun.on = true;
}
#endif
static NX_M0B_COLD int32_t nxTryBatch(Renderer* r, const float* xy, int32_t n) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active) return -2;
    const Bs* bs = bsState.bs;
    if (n <= 0 || bs == nullptr || r == nullptr || r != bs->renderer || !BS_FRONT_IS(r, &bs->outer)) return -1;
    if (bs->outer.drawSprite != NX_RB_PICK(nx, nxDrawSprite)) return 0; // held frame's m0bh record
    if (!nx->inView || !nx->onApp || nx->inFlush) return 0;
    // A G92 swipe must see the VM Draw of each position. G45 tears can claim by owner before recording.
    if (nx->prevTc.drawSprite != NX_CAM_SPRITE && m0bState->battle.group != 45) return 0;
    int32_t tpag; float f[5]; uint32_t color; float alpha;
    CtrNeonX_getRunDraw(&tpag, f, &color, &alpha);
    M0bTc* t = m0bTc; M0b* m = m0bState;
    if (m->battle.group == 20 && m0bNapstaItem(m, M0B_NAPSTA_OBJECT, tpag) != tpag) return 0;
    // The batch's owners: one object for the whole batch (each position's instance its drawable's, or the swarm's one
    // draw instance), and every position admitted under its own instance (the same object does not make the same
    // claims); else each position goes through nxDrawSprite under its own (0), where a refusal syncs with its reason.
    const int32_t* at = CtrUtk_batchAt;
    const Instance* one = CtrUtk_batchInst;
    const Drawable* list = r->runner->cachedDrawables;
    if (at == nullptr && one == nullptr) return 0;
    const Instance* first = at != nullptr ? list[at[0]].instance : one;
    if (first == nullptr || first->objectIndex < 0 || first->objectIndex >= COMPOSE_MAX_OBJECTS) return 0;
#if defined(CTRPORT_TARGET_O3DS)
    if (at != nullptr && nxRefusedRunCovers(nx, r, list, at, n, tpag, f, color, alpha)) return 0;
#endif
    uint32_t detail;
    float admittedAlpha = alpha;
    if (nxAdmitS(nx, r, first, tpag, tpag, f[0], f[1], f[2], f[3], f[4], &admittedAlpha, &detail, nullptr, false) != NX_ADMIT)
        return 0;
    if (detail == NX_TERM_HEART_SEEN) return 0; // (a SOUL's latch is per draw: each position through nxDrawSprite)
    if (at != nullptr) {
        for (int32_t k = 1; k < n; k++) {
            const Instance* ik = list[at[k]].instance;
            if (ik == nullptr || ik->objectIndex != first->objectIndex) return 0;
            if (ik == first) continue;
            float positionAlpha = alpha;
            if (nxAdmitS(nx, r, ik, tpag, tpag, f[0], f[1], f[2], f[3], f[4], &positionAlpha, &detail, nullptr, false) != NX_ADMIT ||
                positionAlpha != admittedAlpha) return 0;
        }
    }
    alpha = admittedAlpha;

    if (t->pair.drawHookOn == 0) {
        if (!nxMakeRoom(nx, 1, (uint32_t) (2 * n), 0)) return 0;
        nhEnsureNotGroup(nx, m);
        uint32_t xo = nx->auxN;
        memcpy(&nx->aux[xo], xy, (size_t) (2 * n) * sizeof(float));
        nx->auxN = xo + (uint32_t) (2 * n);
        uint32_t ci = nx->cmdN++;
        NxCmd* c = &nx->cmds[ci];
        c->op = NX_OP_PLAIN_BATCH;
        c->mask = nx->allMask; c->customIdx = 0; c->flags = 0;
        c->tpag = tpag; c->color = color;
        c->a = f[0]; c->b = f[1]; c->c = f[2]; c->d = f[3]; c->e = f[4];
        c->u0 = xo; c->u1 = (uint32_t) n; c->h = alpha;
        nxBucketPush(nx, ci, c->op, c->mask, 0);
        t->seq += (uint32_t) n; t->n.draws += (uint32_t) n;
        return n;
    }
    uint32_t uown0 = (uint32_t) first->objectIndex;
    if ((m->sited[uown0 / 32u] >> (uown0 % 32u) & 1u) != 0) return 0;
    if (__builtin_expect(nxExcOwned(m, first), 0)) return 0;
    bool scoped0 = m->creates && (m->scoped[uown0 / 32u] >> (uown0 % 32u) & 1u) != 0;
    if (scoped0 && !first->siteAsked) return 0;
    uint16_t site0 = first->siteObject;
    if (at != nullptr) {
        for (int32_t k = 1; k < n; k++) {
            const Instance* ik = list[at[k]].instance;
            if (ik->siteObject != site0 || (scoped0 && !ik->siteAsked)) return 0;
        }
    }
    uint32_t resObj = m0bRuleSiteOf(site0, uown0);
    if (resObj >= NX_MAX_OBJS) return 0;
    uint16_t obj = (uint16_t) resObj;
    uint32_t rgen = nxActiveRuleGen(nx);
    if ((CtrNeonX_mask & NX_OBJ_PERSIST) != 0 && nx->objGen[obj] == rgen) {
        const NxObjRule* rule = &nx->objRule[obj];
        if (rule->kind == NX_OR_PLACE) {
            if ((rule->flags & 3u) != 0u) {
                if (f[4] != 0.0f || f[3] <= 0.0f || f[3] >= 8.0f) return 0;
                float ty = (r->dataWin != nullptr && (uint32_t) tpag < r->dataWin->tpag.count)
                           ? (float) r->dataWin->tpag.items[tpag].targetY : 0.0f;
                float minY = m->frame.viewY + 2.5f * m->frame.cy + (f[1] - ty) * f[3];
                for (int32_t i = 0; i < n; i++) if (xy[2 * i + 1] <= minY) return 0;
            }
            if (rule->place0 >= COMPOSE_MAX_PLACEMENTS) return 0;
            NxPlaceMap* pm = &nx->placeMap[rule->place0];
            if (pm->placeGen != nx->placeGen || (pm->kind != 1u && pm->kind != 2u)) return 0;
            if (nx->logicalArmed != 0u && pm->alphaMul != 1.0f) return 0;
            if (!nxMakeRoom(nx, 1, (uint32_t) (2 * n), 0)) return 0;
            nhEnsureNotGroup(nx, m);
            uint8_t tg;
            if (pm->kind == 1u) {
                tg = pm->mask;
            } else {
                if (pm->sliceGen == nx->sliceGen && pm->sliceTag != 0u) tg = pm->sliceTag;
                else {
                    tg = nxAddCustomSet(nx, pm->cust, pm->custN);
                    if (tg == 0u) return 0;
                    pm->sliceTag = tg; pm->sliceGen = nx->sliceGen;
                }
            }
            uint32_t xo = nx->auxN;
            memcpy(&nx->aux[xo], xy, (size_t) (2 * n) * sizeof(float));
            nx->auxN = xo + (uint32_t) (2 * n);
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_PLAIN_BATCH;
            nxPushMask(c, tg); c->flags = 0;
            c->tpag = tpag; c->color = color;
            c->a = f[0]; c->b = f[1]; c->c = f[2]; c->d = f[3]; c->e = f[4];
            c->u0 = xo; c->u1 = (uint32_t) n; c->h = alpha * pm->alphaMul;
            nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
            t->seq += (uint32_t) n; t->n.draws += (uint32_t) n;
            nxMarkSeen(t, rule->place0, (uint32_t) n);
            return n;
        }
        if (rule->kind == NX_OR_FIXED || (rule->kind == NX_OR_FIXED_SAFE_SM && f[4] == 0.0f && f[3] > 0.0f && f[3] < 8.0f)) {
            if (rule->kind == NX_OR_FIXED_SAFE_SM) {
                float ty = (r->dataWin != nullptr && (uint32_t) tpag < r->dataWin->tpag.count)
                           ? (float) r->dataWin->tpag.items[tpag].targetY : 0.0f;
                float minY = m->frame.viewY + 2.5f * m->frame.cy + (f[1] - ty) * f[3];
                for (int32_t i = 0; i < n; i++) if (xy[2 * i + 1] <= minY) return 0;
            }
            if (!nxMakeRoom(nx, 1, (uint32_t) (2 * n), 0)) return 0;
            nhEnsureNotGroup(nx, m);
            uint32_t xo = nx->auxN;
            memcpy(&nx->aux[xo], xy, (size_t) (2 * n) * sizeof(float));
            nx->auxN = xo + (uint32_t) (2 * n);
            uint32_t ci = nx->cmdN++;
            NxCmd* c = &nx->cmds[ci];
            c->op = NX_OP_PLAIN_BATCH;
            c->mask = rule->mask0; c->customIdx = 0; c->flags = 0;
            c->tpag = tpag; c->color = color;
            c->a = f[0]; c->b = f[1]; c->c = f[2]; c->d = f[3]; c->e = f[4];
            c->u0 = xo; c->u1 = (uint32_t) n; c->h = alpha;
            nxBucketPush(nx, ci, c->op, c->mask, 0);
            t->seq += (uint32_t) n; t->n.draws += (uint32_t) n;
            nxMarkSeen(t, rule->place0, (uint32_t) n);
            return n;
        }
        if (rule->kind == NX_OR_INST_Y && rule->auxGen == nx->lineGen) {
            if (rule->marginMask != 0) {
                if (f[4] != 0.0f || f[3] <= 0.0f) return 0;
                float ty = (r->dataWin != nullptr && (uint32_t) tpag < r->dataWin->tpag.count)
                           ? (float) r->dataWin->tpag.items[tpag].targetY : 0.0f;
                float minY = m->frame.viewY + 2.5f * m->frame.cy + (f[1] - ty) * f[3];
                for (int32_t i = 0; i < n; i++) {
                    uint32_t br = (xy[2 * i + 1] >= rule->line0) ? 0u : 1u;
                    if ((rule->marginMask >> br & 1u) != 0 && xy[2 * i + 1] <= minY) return 0;
                }
            }
            nhEnsureNotGroup(nx, m);
            int32_t i = 0;
            while (i < n) {
                uint32_t br0 = (xy[2 * i + 1] >= rule->line0) ? 0u : 1u;
                uint8_t mk = br0 == 0u ? rule->mask0 : rule->mask1;
                uint8_t pl = br0 == 0u ? rule->place0 : rule->place1;
                int32_t j = i + 1;
                while (j < n && (((xy[2 * j + 1] >= rule->line0) ? 0u : 1u) == br0)) j++;
                uint32_t cnt = (uint32_t) (j - i);
                if (!nxMakeRoom(nx, 1, 2u * cnt, 0)) return i;
                uint32_t xo = nx->auxN;
                memcpy(&nx->aux[xo], &xy[2 * i], (size_t) (2u * cnt) * sizeof(float));
                nx->auxN = xo + 2u * cnt;
                uint32_t ci = nx->cmdN++;
                NxCmd* c = &nx->cmds[ci];
                c->op = NX_OP_PLAIN_BATCH;
                c->mask = mk; c->customIdx = 0; c->flags = 0;
                c->tpag = tpag; c->color = color;
                c->a = f[0]; c->b = f[1]; c->c = f[2]; c->d = f[3]; c->e = f[4];
                c->u0 = xo; c->u1 = cnt; c->h = alpha;
                nxBucketPush(nx, ci, c->op, c->mask, 0);
                t->seq += cnt; t->n.draws += cnt;
                nxMarkSeen(t, pl, cnt);
                i = j;
            }
            return n;
        }
    }
#if defined(CTRPORT_TARGET_O3DS)
    if (at != nullptr) nxRefusedRunLatch(nx, r, list, at, n, obj, rgen, tpag, f, color, alpha);
#endif
    return 0;
}

static NX_M0B_CODE int32_t nxTryRunAt(Renderer* r, float x, float y, float ang, int32_t turned) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active) return -2;
    const Bs* bs = bsState.bs;
    if (bs == nullptr || r == nullptr || r != bs->renderer || !BS_FRONT_IS(r, &bs->outer) ||
        bs->outer.drawSprite != NX_RB_PICK(nx, nxDrawSprite)) return 1;
    if (!nx->inView || !nx->onApp || nx->inFlush) return 1;
    int32_t tpag; float f[5]; uint32_t color; float alpha;
    CtrNeonX_getRunDraw(&tpag, f, &color, &alpha);
    NX_RB_PICK(nx, nxDrawSprite)(r, tpag, x, y, f[0], f[1], f[2], f[3], turned ? ang : f[4], color, alpha);
    return 2;
}

#if defined(CTRPORT_STRIPFRONT)
NX_M0B_INL uint8_t nxStripsDisjointY(const CtrStripPart* parts, uint32_t n) {
    if (n == 0) return 0u;
    bool incY = true, decY = true, incX = true, decX = true;
    bool checkV2 = (CtrNeonX_mask & NH_STRIP_V2) != 0;
    float pyInc = -1.0e30f, pyDec = 1.0e30f;
    float pxInc = -1.0e30f, pxDec = 1.0e30f;
    for (uint32_t i = 0; i < n; i++) {
        const CtrStripPart* q = &parts[i];
        if (!(q->sw > 0.0f && q->sh > 0.0f && q->ys > 0.0f && q->xs != 0.0f)) {
            if (checkV2 && (q->sw <= 0.0f || q->sh <= 0.0f)) continue;
            return 0u;
        }
        float y0 = q->y, y1 = q->y + q->sh * q->ys;
        if (y0 < pyInc) incY = false; else pyInc = y1;
        if (!checkV2) {
            if (!incY) return 0u;
            continue;
        }
        if (y1 > pyDec) decY = false; else pyDec = y0;
        float x0 = q->x, x1 = q->x + q->sw * q->xs;
        float lx = x0 < x1 ? x0 : x1, rx = x0 < x1 ? x1 : x0;
        if (lx < pxInc) incX = false; else pxInc = rx;
        if (rx > pxDec) decX = false; else pxDec = lx;
        if (!incY && !decY && !incX && !decX) return 0u;
    }
    return (incY || (checkV2 && (decY || incX || decX))) ? 1u : 0u;
}

static NX_M0B_COLD void nxPushStripCmd(NxState* nx, uint8_t tag, int32_t tpag, const CtrStripPart* parts,
                                       uint32_t n, uint32_t color, float alpha) {
    nhEnsureNotGroup(nx, m0bState);
    uint32_t ao = nx->auxN;
    for (uint32_t i = 0; i < n; i++) {
        float* dst = &nx->aux[ao + i * 8u];
        dst[0] = parts[i].sx; dst[1] = parts[i].sy; dst[2] = parts[i].sw; dst[3] = parts[i].sh;
        dst[4] = parts[i].x;  dst[5] = parts[i].y;  dst[6] = parts[i].xs; dst[7] = parts[i].ys;
    }
    nx->auxN = ao + n * 8u;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_STRIPS;
    nxPushMask(c, tag);
    c->flags = nxStripsDisjointY(parts, n);
    c->tpag = tpag; c->color = color; c->u0 = ao; c->u1 = n; c->h = alpha;
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
}

static NX_M0B_COLD void nxMaybeKickStrips(NxState* nx, Renderer* r, uint32_t n, float alpha) {
    if ((CtrNeonX_mask & NH_NO_KICK) != 0) return;
    if (n >= 16u && alpha > 0.002f && m0bTcKick != 0 && nx->cmdN <= 16u) {
        nxFlushNow(nx, false, 0);
        uint64_t kt0 = nx->prof ? svcGetSystemTick() : 0;
        m0bTcKickEnd(r, n, alpha);
        if (nx->prof) {
            uint64_t kd = svcGetSystemTick() - kt0;
            nx->prof->sumStripsKick += kd;
            nx->prof->fKick += kd;
        }
    }
}

#endif // CTRPORT_STRIPFRONT, closed for nhCamsShareSpace: nhGlyphPuts (M5) calls it in every recipe, New included.
// Whether two of the set's cameras (mask's, on) draw to one panel over a shared rectangle. Replay may switch puts at a
// different point from stock (text calls stock batches together, a whole strip run), so neither is safe where they meet.
static NX_M0B_COLD bool nhCamsShareSpace(const TwoCamCamera* cams, uint32_t camN, uint8_t mask) {
    for (uint32_t i = 0; i < camN; i++) {
        const TwoCamCamera* a = &cams[i];
        if ((mask >> i & 1u) == 0 || !a->on) continue;
        for (uint32_t j = i + 1u; j < camN; j++) {
            const TwoCamCamera* b = &cams[j];
            if ((mask >> j & 1u) == 0 || !b->on || a->panel != b->panel) continue;
            if (a->clip[0] < b->clip[2] && b->clip[0] < a->clip[2] && a->clip[1] < b->clip[3] && b->clip[1] < a->clip[3])
                return true;
        }
    }
    return false;
}
#if defined(CTRPORT_STRIPFRONT)
// drain: room is made by drawing the work so far (nxMakeRoom, nxFlushNow); else nothing drains and a strip run that does
// not fit in what is left is refused (false), so a caller's several runs stay one transaction it can take back.
// Order (M5): the cameras draw each strip, then its copies, so a copy may lie under a later strip. A base command and
// a copy command a camera keep that order while no strip lands on an earlier strip's copy (room space, widened past
// the replay's snap); the run is cut into segments where one does, and refused past NH_REFL_SEGS of them or when its
// cameras' pictures meet (nhCamsShareSpace).
enum { NH_REFL_SEGS = 16 };
static NX_M0B_COLD bool nxEmitReflectStrips(NxState* nx, const M0b* m, Renderer* r,
                                            const TwoCamCamera* camArr, uint32_t camN, uint8_t camMask,
                                            bool useCustom, bool wantReflect, bool guarded,
                                            int32_t tpag, const CtrStripPart* parts, uint32_t n,
                                            uint32_t color, float alpha, bool drain) {
    const ComposeFrame* f = &m->frame;
    const ComposeExtendView view = { f->viewY, f->cy };
    ComposeExtendReflectPrep preps[TWOCAM_MAX];
    bool prepOn[TWOCAM_MAX] = { false };
    bool anyPrep = false;
    if (wantReflect) {
        for (uint32_t ci = 0; ci < camN; ci++) {
            const TwoCamCamera* c = &camArr[ci];
            if ((!useCustom && (camMask >> ci & 1u) == 0) || !c->on) continue;
            if ((int32_t) c->clip[1] - (int32_t) c->dy >= 0 && (int32_t) c->clip[3] - (int32_t) c->dy <= 240) continue;
            const ComposePiece pc = {
                .panel = c->panel == TWOCAM_PANEL_BOTTOM ? COMPOSE_PANEL_BOTTOM : COMPOSE_PANEL_TOP,
                .op = COMPOSE_OP_TRANSLATE, .alpha = 255u, .dx = (float) c->dx, .dy = (float) c->dy,
                .clipRect = { .x0 = c->clip[0], .y0 = c->clip[1], .x1 = c->clip[2], .y1 = c->clip[3] },
            };
            prepOn[ci] = ComposeExtend_reflectPrep(&pc, &view, &preps[ci]);
            if (prepOn[ci]) anyPrep = true;
        }
    }
    if ((n > 1u || anyPrep) && nhCamsShareSpace(camArr, camN, useCustom ? 0xFFu : camMask)) return false;
    uint32_t segAt[NH_REFL_SEGS];
    uint16_t segCnt[NH_REFL_SEGS][TWOCAM_MAX];
    float segBox[TWOCAM_MAX][4];
    bool segHas[TWOCAM_MAX] = { false };
    uint32_t segN = 1;
    segAt[0] = 0;
    memset(segCnt, 0, sizeof(segCnt));
    const float mg = 1.0f + 2.0f * f->cy;
    uint32_t rcnt[TWOCAM_MAX] = { 0 };
    uint32_t totalExtra = 0;
    uint32_t extraCmds = 0;
    bool stripV2 = (CtrNeonX_mask & NH_STRIP_V2) != 0;
    bool singlePass = stripV2;
    NxProf* prof = nx->prof;
    if (anyPrep || guarded) {
        for (uint32_t si = 0; si < n; si++) {
            const CtrStripPart* q = &parts[si];
            if (stripV2 && (q->sw == 0.0f || q->sh == 0.0f || q->xs == 0.0f || q->ys == 0.0f)) {
                continue; // skip empty zero-size strips without aborting whole run!
            }
            if (!(q->sw > 0.0f && q->sh > 0.0f && q->ys > 0.0f && q->xs != 0.0f) ||
                m0bFastOdd(q->sx) || m0bFastOdd(q->sy) || m0bFastOdd(q->sw) || m0bFastOdd(q->sh) ||
                m0bFastOdd(q->x) || m0bFastOdd(q->y) || m0bFastOdd(q->xs) || m0bFastOdd(q->ys)) {
                if (prof) prof->stripFail6Sub[0]++;
                return false;
            }
            if (guarded) {
                float top = 0.0f, bottom = 0.0f;
                uint32_t unknown = 0;
                if (!m0bTcPartYBounds(r, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys,
                                      alpha, &unknown, &top, &bottom)) {
                    if (prof) prof->stripFail6Sub[1]++;
                    return false;
                }
                bool exactMargin = (CtrNeonX_mask & NH_RULE_V3B) != 0u;
                float checkY = (wantReflect || exactMargin) ? bottom : top;
                float limY = exactMargin ? f->viewY : (f->viewY + 2.5f * f->cy);
                if (!(checkY > limY)) {
                    if (prof) prof->stripFail6Sub[2]++;
                    return false;
                }
            }
            if (anyPrep) {
                float bx0 = q->x, bx1 = q->x + q->sw * q->xs;
                if (bx1 < bx0) { float sw = bx0; bx0 = bx1; bx1 = sw; }
                bx0 -= mg, bx1 += mg;
                float by0 = q->y - mg, by1 = q->y + q->sh * q->ys + mg;
                bool cut = false;
                for (uint32_t ci = 0; ci < camN && !cut; ci++) {
                    cut = segHas[ci] && segBox[ci][0] < bx1 && bx0 < segBox[ci][2] && segBox[ci][1] < by1 && by0 < segBox[ci][3];
                }
                if (cut) {
                    if (segN == NH_REFL_SEGS) return false;
                    segAt[segN++] = si;
                    memset(segHas, 0, sizeof(segHas));
                }
                const ComposeExtendPart part = { q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys };
                for (uint32_t ci = 0; ci < camN; ci++) {
                    if (!prepOn[ci]) continue;
                    ComposeExtendPart copies[COMPOSE_EXTEND_REFLECT_MAX];
                    uint32_t got = ComposeExtend_reflectFast(&part, &preps[ci], copies);
                    if (got == 0) continue;
                    if (segCnt[segN - 1u][ci] == 0) extraCmds++;
                    segCnt[segN - 1u][ci] = (uint16_t) (segCnt[segN - 1u][ci] + got);
                    for (uint32_t k = 0; k < got; k++) {
                        const ComposeExtendPart* e = &copies[k];
                        float ex0 = e->x, ex1 = e->x + e->sw * e->xs, ey0 = e->y, ey1 = e->y + e->sh * e->ys;
                        if (ex1 < ex0) { float sw = ex0; ex0 = ex1; ex1 = sw; }
                        if (ey1 < ey0) { float sw = ey0; ey0 = ey1; ey1 = sw; }
                        float* b = segBox[ci];
                        if (!segHas[ci]) { b[0] = ex0; b[1] = ey0; b[2] = ex1; b[3] = ey1; segHas[ci] = true; continue; }
                        if (ex0 < b[0]) b[0] = ex0;
                        if (ey0 < b[1]) b[1] = ey0;
                        if (ex1 > b[2]) b[2] = ex1;
                        if (ey1 > b[3]) b[3] = ey1;
                    }
                    if (singlePass && ci < TWOCAM_MAX && rcnt[ci] + got <= 512u) {
                        memcpy(&nx->reflBuf[ci][rcnt[ci]], copies, got * sizeof(ComposeExtendPart));
                    } else {
                        singlePass = false;
                    }
                    rcnt[ci] += got;
                    totalExtra += got;
                }
            }
        }
    }
    if (drain ? !nxMakeRoom(nx, segN + extraCmds, (n + totalExtra) * 8u, 0u)
              : nx->cmdN + segN + extraCmds > NX_MAX_CMDS || nx->auxN + (n + totalExtra) * 8u > NX_MAX_AUX) {
        if (prof) prof->stripFail6Sub[3]++;
        return false;
    }
    nhEnsureNotGroup(nx, m);
    uint8_t baseTag = camMask;
    uint8_t reflTag[TWOCAM_MAX] = { 0 };
    if (useCustom) {
        if (nx->customSetN + 1u + extraCmds > NX_MAX_CUSTOM_SET ||
            nx->extraCamN + camN + extraCmds > NX_MAX_EXTRA_CAMS) {
            if (!drain) { if (prof) prof->stripFail6Sub[3]++; return false; }
            nxFlushNow(nx, true, 0);
        }
        baseTag = nxAddCustomSet(nx, camArr, camN);
        if (baseTag == 0) { if (prof) prof->stripFail6Sub[3]++; return false; }
        for (uint32_t ci = 0; ci < camN; ci++) {
            if (rcnt[ci] == 0) continue;
            reflTag[ci] = nxAddCustomSet(nx, &camArr[ci], 1u);
            if (reflTag[ci] == 0) { if (prof) prof->stripFail6Sub[3]++; return false; }
        }
    } else {
        for (uint32_t ci = 0; ci < camN; ci++) reflTag[ci] = (uint8_t) (1u << ci);
    }
    bool batchMirrored = (CtrNeonX_mask & NH_STRIP_BATCH) != 0;
    uint32_t rAt[TWOCAM_MAX] = { 0 }; // (each camera's next copy in reflBuf)
    for (uint32_t s = 0; s < segN; s++) {
        uint32_t s0 = segAt[s], s1 = s + 1u < segN ? segAt[s + 1u] : n;
        nxPushStripCmd(nx, baseTag, tpag, parts + s0, s1 - s0, color, alpha);
        for (uint32_t ci = 0; ci < camN; ci++) {
            if (segCnt[s][ci] == 0) continue;
            uint32_t ao = nx->auxN;
            uint32_t wrote = 0;
            float prevEnd = -1.0e30f;
            uint8_t disj = 1u;
            uint8_t allValid = 1u;
            if (singlePass && ci < TWOCAM_MAX) {
                uint32_t r0 = rAt[ci], rn = segCnt[s][ci];
                rAt[ci] = r0 + rn;
                const ComposeExtendPart* rb = &nx->reflBuf[ci][r0];
                for (uint32_t k = 0; k < rn; k++) {
                    const ComposeExtendPart* e = &rb[k];
                    float* dst = &nx->aux[ao + wrote * 8u];
                    dst[0] = e->sx; dst[1] = e->sy; dst[2] = e->sw; dst[3] = e->sh;
                    dst[4] = e->x;  dst[5] = e->y;  dst[6] = e->xs; dst[7] = e->ys;
                    if (!(e->sw > 0.0f && e->sh > 0.0f && e->xs != 0.0f && e->ys != 0.0f)) allValid = 0u;
                    if (!(e->sw > 0.0f && e->sh > 0.0f && e->ys > 0.0f && e->xs != 0.0f) || e->y < prevEnd) disj = 0u;
                    else prevEnd = e->y + e->sh * e->ys;
                    wrote++;
                }
            } else {
                for (uint32_t si = s0; si < s1; si++) {
                    const CtrStripPart* q = &parts[si];
                    if (stripV2 && (q->sw == 0.0f || q->sh == 0.0f || q->xs == 0.0f || q->ys == 0.0f)) continue;
                    const ComposeExtendPart part = { q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys };
                    ComposeExtendPart copies[COMPOSE_EXTEND_REFLECT_MAX];
                    uint32_t got = ComposeExtend_reflectFast(&part, &preps[ci], copies);
                    for (uint32_t k = 0; k < got; k++) {
                        const ComposeExtendPart* e = &copies[k];
                        float* dst = &nx->aux[ao + wrote * 8u];
                        dst[0] = e->sx; dst[1] = e->sy; dst[2] = e->sw; dst[3] = e->sh;
                        dst[4] = e->x;  dst[5] = e->y;  dst[6] = e->xs; dst[7] = e->ys;
                        if (!(e->sw > 0.0f && e->sh > 0.0f && e->xs != 0.0f && e->ys != 0.0f)) allValid = 0u;
                        if (!(e->sw > 0.0f && e->sh > 0.0f && e->ys > 0.0f && e->xs != 0.0f) || e->y < prevEnd) disj = 0u;
                        else prevEnd = e->y + e->sh * e->ys;
                        wrote++;
                    }
                }
            }
            nx->auxN = ao + wrote * 8u;
            uint32_t cmdIdx = nx->cmdN++;
            NxCmd* c = &nx->cmds[cmdIdx];
            c->op = NX_OP_STRIPS;
            nxPushMask(c, reflTag[ci]);
            // Mirrored reflected strips have ys < 0; NH_STRIP_BATCH sets flag 2u so tile-column batching handles them!
            c->flags = (uint8_t) (disj | ((batchMirrored && allValid) ? 2u : 0u));
            c->tpag = tpag; c->color = color; c->u0 = ao; c->u1 = wrote; c->h = alpha;
            nxBucketPush(nx, cmdIdx, c->op, c->mask, c->customIdx);
            if (nx->logicalArmed != 0u) nxMarkLogicalSkip(nx, cmdIdx);
        }
    }
    return true;
}

// Per-strip deferred split fallback when guarded nxEmitReflectStrips hits an unproved strip
// (e.g. Asriel t14 Hyper Goner: ~25/82 strips unproved -> handles base & custom shaken cameras so
// ALL 427/427 Hyper Goner frames stay deferred for backward opaque-cover occlusion culling!).
static NX_M0B_COLD bool nhEmitGuardedStripsSplit(NxState* nx, M0bTc* t, M0b* m, Renderer* r,
                                                 const TwoCamCamera* camArr, uint32_t camN,
                                                 uint8_t camMask, bool useCustom, uint8_t place,
                                                 bool wantRefl, bool askedOnce,
                                                 int32_t tpag, const CtrStripPart* parts, uint32_t n,
                                                 uint32_t color, float rawAlpha, float effAlpha) {
    if (!nx->curState.plainWorld || !m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m)) return false;
    const ComposeFrame* f = &m->frame;
    bool exactMargin = (CtrNeonX_mask & NH_RULE_V3B) != 0u;
    float limY = exactMargin ? f->viewY : (f->viewY + 2.5f * f->cy);
    bool skipOneSeen = askedOnce;
    uint32_t runStart = 0u;
    for (uint32_t si = 0; si <= n; si++) {
        bool pass = false;
        if (si < n) {
            const CtrStripPart* q = &parts[si];
            if (q->sw == 0.0f || q->sh == 0.0f || q->xs == 0.0f || q->ys == 0.0f) {
                pass = true;
            } else if (q->sw > 0.0f && q->sh > 0.0f && q->ys > 0.0f && q->xs != 0.0f &&
                       !m0bFastOdd(q->sx) && !m0bFastOdd(q->sy) && !m0bFastOdd(q->sw) && !m0bFastOdd(q->sh) &&
                       !m0bFastOdd(q->x) && !m0bFastOdd(q->y) && !m0bFastOdd(q->xs) && !m0bFastOdd(q->ys)) {
                float top = 0.0f, bottom = 0.0f;
                uint32_t unk = 0u;
                if (m0bTcPartYBounds(r, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys,
                                     rawAlpha, &unk, &top, &bottom) &&
                    ((wantRefl || exactMargin ? bottom : top) > limY)) {
                    pass = true;
                }
            }
        }
        if (pass) continue;
        if (si > runStart) {
            uint32_t rn = si - runStart;
            nhEnsureNotGroup(nx, m);
            bool sent = (wantRefl || useCustom)
                ? nxEmitReflectStrips(nx, m, r, camArr, camN, camMask, useCustom, wantRefl, false,
                                      tpag, parts + runStart, rn, color, effAlpha, true)
                : ((rn == 1u || !nhCamsShareSpace(camArr, camN, camMask)) && nxMakeRoom(nx, 1u, rn * 8u, 0u) &&
                   (nxPushStripCmd(nx, camMask, tpag, parts + runStart, rn, color, effAlpha), true));
            if (sent) {
                t->seq += rn; t->n.draws += rn;
                uint32_t add = skipOneSeen ? (rn - 1u) : rn;
                skipOneSeen = false;
                if (add > 0u) nxMarkSeen(t, place, add);
            } else {
                for (uint32_t k = runStart; k < si; k++) {
                    const CtrStripPart* q = &parts[k];
                    NX_RB_PICK(nx, nxDrawSpritePart)(r, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys,
                                                     0.0f, 0.0f, 0.0f, color, rawAlpha);
                }
                skipOneSeen = false;
            }
        }
        if (si < n) {
            // (the part entry's own admission first; an extend refusal is then recorded by nhTryDeferExtendPart)
            const CtrStripPart* q = &parts[si];
            NX_RB_PICK(nx, nxDrawSpritePart)(r, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f, 0.0f,
                                             0.0f, color, rawAlpha);
            skipOneSeen = false;
        }
        runStart = si + 1u;
    }
    return true;
}

// A strip run, recorded whole or not at all: 0xFFFFFFFF after nxSync (the run goes on through the cameras' own part
// entry, m0bTcStrips' body, nxCamTable), CTR_STRIPS_ROUTE outside the recorded view, else CTR_STRIPS_TAKEN. One
// exception (NH_STRIP_V2): a guarded reflect run with unproved strips is taken split (nhEmitGuardedStripsSplit), its
// proved runs recorded and each unproved strip sent through the part entry (nxDrawSpritePart, its own admission).
// failWhy is the profiler's finer split of NX_WHY_STRIPS (NxProf.stripFailWhy).
static NX_M0B_COLD uint32_t nxTryStrips(Renderer* r, int32_t tpag, const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active) return 0xFFFFFFFFu;
    if (!nx->inView || !nx->onApp || nx->inFlush) return CTR_STRIPS_ROUTE;
    NxProf* prof = nx->prof;
    uint64_t st0 = prof ? svcGetSystemTick() : 0;
    uint64_t kick0 = prof ? prof->fKick : 0;
    uint64_t rep0 = prof ? prof->fReplay : 0;
    uint32_t failWhy = 7u;
    const Instance* landInst = nullptr;
    NxCacheUndo undo = { .at = nullptr };
    uint32_t why = NX_WHY_CAP, detail = 0;
    if (n == 0 || n > 256u) { failWhy = 0u; goto strip_fail; }
    why = nxAdmitSlot(nx, r, NX_SLOT_P, nxOwner(r), tpag, &detail, false);
    if (__builtin_expect(why != NX_ADMIT, 0)) goto strip_fail;
    why = NX_WHY_STRIPS;
    M0bTc* t = m0bTc;
    M0b* m = m0bState;
    if (t->pair.drawHookOn == 0) {
        uint32_t pc = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
        if (!(n > 1u && nhCamsShareSpace(t->pair.cam, pc, nx->allMask)) && nxMakeRoom(nx, 1u, n * 8u, 0u)) {
            nxPushStripCmd(nx, nx->allMask, tpag, parts, n, color, alpha);
            t->seq += n; t->n.draws += n;
            nxMaybeKickStrips(nx, r, n, alpha);
            goto strip_ok;
        }
        why = NX_WHY_CAP; failWhy = 1u;
        goto strip_fail;
    }
    if (r->runner != nullptr && r->runner->vmContext != nullptr) {
        const VMContext* vm = r->runner->vmContext;
        const Instance* inst = vm->currentInstance;
        M0bTcFastHit hit;
        uint8_t need = 0, unland = 0;
        uint16_t obj = 0;
        uint32_t oc = 0, key = 0;
        const M0bTcRuleCache* rule = nullptr;
        uint32_t sSited = t->n.leanMissSited, sMiss = t->n.leanMissMiss, sUnland = t->n.leanMissUnland;
        uint32_t sRow = t->n.declined[M0B_TC_DECLINE_ROW], sLand = t->n.declined[M0B_TC_DECLINE_LANDED];
        bool direct = m0bTcLookupCore(t, m, vm, inst, COMPOSE_CALL_SPRITE, tpag, true, &hit, &need, &obj, &oc, &key, &unland, &rule);
        // (the ask below is ahead: it counts nothing, and a run recorded is credited its n draws once)
        if (!direct && need != 2 && need != 4) {
            t->n.leanMissSited = sSited; t->n.leanMissMiss = sMiss; t->n.leanMissUnland = sUnland;
            t->n.declined[M0B_TC_DECLINE_ROW] = sRow; t->n.declined[M0B_TC_DECLINE_LANDED] = sLand;
            if (need != 0 || obj >= NX_MAX_OBJS || m0bTcExcTracked(m, obj)) {
                failWhy = 2u;
            } else {
                const CtrStripPart* p0 = &parts[0];
                float bx0 = p0->x, bx1 = p0->x + p0->sw * p0->xs;
                float by0 = p0->y, by1 = p0->y + p0->sh * p0->ys;
                M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, p0->x, p0->y, alpha, 1);
                q.ahead = 2;
                M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, 0.0f, 0.0f,
                           bx0 < bx1 ? bx0 : bx1, by0 < by1 ? by0 : by1,
                           bx0 < bx1 ? bx1 : bx0, by0 < by1 ? by1 : by0);
                const TwoCamDrawAnswer* a = TwoCam_askDraw(&t->pair, m0bTcSite, &q, &t->answer);
                if (q.landWant) landInst = m0bTcInst(&q);
                uint8_t kf = a->reserved2[0], pl = a->reserved2[1];
                uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
                uint8_t amask = (uint8_t) (a->mask & ((1u << cams) - 1u));
                bool keepSiteOrWide = ((kf & 3u) == TWOCAM_KEEP_SITE) || ((kf & TWOCAM_KEEP_OBJWIDE) != 0);
                if (q.excFault != 0 || a->route != 0) {
                    failWhy = 3u;
                } else if ((a->fill & amask) != 0 || amask == 0 || !keepSiteOrWide ||
                           (kf & (TWOCAM_KEEP_STAY | TWOCAM_KEEP_UNLANDED)) != 0) {
                    failWhy = 4u;
                } else {
                    int32_t fadeVal = -1;
                    bool fadeMixed = false;
                    for (uint32_t ci = 0; ci < cams; ci++) {
                        if ((amask >> ci & 1u) == 0) continue;
                        int32_t av = (int32_t) a->alpha[ci];
                        if (fadeVal < 0) fadeVal = av;
                        else if (fadeVal != av) { fadeMixed = true; break; }
                    }
                    bool wantRefl = (kf & TWOCAM_KEEP_REFLECT) != 0;
                    bool guarded = ((kf & TWOCAM_KEEP_MARGIN) != 0) || !nx->curState.plainWorld;
                    if (fadeMixed) {
                        if ((CtrNeonX_mask & NH_STRIP_BATCH) != 0 && nx->logicalArmed == 0u) {
                            // One transaction over the cameras: the group run closed first (as any recorded strip run
                            // closes it), room made once, then no camera's run drains (drain false), so a later camera
                            // refused takes every earlier one back and the cameras draw the whole run once.
                            nhEnsureNotGroup(nx, m);
                            if (nx->cmdN + cams * 2u > NX_MAX_CMDS || nx->auxN + cams * n * 24u > NX_MAX_AUX ||
                                nx->customSetN + cams * 2u > NX_MAX_CUSTOM_SET || nx->extraCamN + cams * 2u > NX_MAX_EXTRA_CAMS) {
                                nxFlushNow(nx, true, 0);
                            }
                            uint32_t svCmd = nx->cmdN, svAux = nx->auxN, svCs = nx->customSetN, svEc = nx->extraCamN;
                            uint32_t svBkt[NX_BUCKETS_N];
                            memcpy(svBkt, nx->bucketN, sizeof(svBkt));
                            TwoCamCamera fc[TWOCAM_MAX];
                            float fa[TWOCAM_MAX];
                            uint32_t fn = 0;
                            for (uint32_t ci = 0; ci < cams && fn < TWOCAM_MAX; ci++) {
                                if ((amask >> ci & 1u) == 0 || a->alpha[ci] == 0u) continue;
                                TwoCamCamera c = t->pair.cam[ci];
                                if ((a->moved >> ci & 1u) != 0) { c.panel = a->panel[ci]; c.dx = a->dx[ci]; c.dy = a->dy[ci]; }
                                if ((a->clipped >> ci & 1u) != 0) memcpy(c.clip, a->clip[ci], sizeof(c.clip));
                                c.on = c.clip[0] < c.clip[2] && c.clip[1] < c.clip[3];
                                if (!c.on) continue;
                                fa[fn] = a->alpha[ci] == 255u ? alpha : alpha * ((float) a->alpha[ci] * (1.0f / 255.0f));
                                fc[fn++] = c;
                            }
                            // (each camera's run whole, one camera after the other: only while their pictures cannot
                            // meet, as the stock order draws each strip through every camera first; M5)
                            bool allOk = !nhCamsShareSpace(fc, fn, 0xFFu) || (n == 1u && !wantRefl);
                            for (uint32_t fi = 0; allOk && fi < fn; fi++) {
                                allOk = nxEmitReflectStrips(nx, m, r, &fc[fi], 1u, 0u, true, wantRefl, guarded,
                                                            tpag, parts, n, color, fa[fi], false);
                            }
                            if (allOk) {
                                t->seq += n; t->n.draws += n;
                                nxMarkSeen(t, pl, n);
                                nxMaybeKickStrips(nx, r, n, alpha);
                                goto strip_ok;
                            }
                            nx->cmdN = svCmd; nx->auxN = svAux; nx->customSetN = svCs; nx->extraCamN = svEc;
                            memcpy(nx->bucketN, svBkt, sizeof(svBkt));
                            failWhy = 6u;
                        } else {
                            failWhy = 5u;
                        }
                    } else {
                        bool plainAlpha = (fadeVal < 0 || fadeVal == 255);
                        bool movedOrClip = ((a->moved | a->clipped) & amask) != 0;
                        if (plainAlpha && !movedOrClip && (kf & 3u) == TWOCAM_KEEP_SITE) {
                            nxCacheStore(t, &t->lastSite, amask, kf, pl, &undo);
                            direct = m0bTcLookupCore(t, m, vm, inst, COMPOSE_CALL_SPRITE, tpag, true, &hit, &need, &obj, &oc, &key, &unland, &rule);
                        } else {
                            TwoCamCamera cc[TWOCAM_MAX];
                            uint32_t cn = 0;
                            for (uint32_t ci = 0; ci < cams && cn < TWOCAM_MAX; ci++) {
                                if ((amask >> ci & 1u) == 0) continue;
                                TwoCamCamera c = t->pair.cam[ci];
                                if ((a->moved >> ci & 1u) != 0) { c.panel = a->panel[ci]; c.dx = a->dx[ci]; c.dy = a->dy[ci]; }
                                if ((a->clipped >> ci & 1u) != 0) memcpy(c.clip, a->clip[ci], sizeof(c.clip));
                                c.on = c.clip[0] < c.clip[2] && c.clip[1] < c.clip[3];
                                if (c.on) cc[cn++] = c;
                            }
                            float effAlpha = plainAlpha ? alpha : alpha * ((float) fadeVal * (1.0f / 255.0f));
                            if (nx->logicalArmed != 0u && !plainAlpha) {
                                failWhy = 5u;
                            } else if (cn > 0 && nxEmitReflectStrips(nx, m, r, cc, cn, 0u, true, wantRefl, guarded,
                                                              tpag, parts, n, color, effAlpha, true)) {
                                t->seq += n; t->n.draws += n;
                                nxMarkSeen(t, pl, n);
                                nxMaybeKickStrips(nx, r, n, effAlpha);
                                goto strip_ok;
                            } else if (cn > 0 && (CtrNeonX_mask & NH_STRIP_V2) != 0 &&
                                nhEmitGuardedStripsSplit(nx, t, m, r, cc, cn, 0u, true, pl, wantRefl, false,
                                                         tpag, parts, n, color, alpha, effAlpha)) {
                                nxMaybeKickStrips(nx, r, n, effAlpha);
                                goto strip_ok;
                            } else {
                                failWhy = 6u;
                            }
                        }
                    }
                }
            }
        }
        if ((direct || need == 2 || need == 4) && hit.mask != 0 && !m0bTcExcTracked(m, obj)) {
            uint32_t seenAdd = n;
            uint32_t pc = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
            if (direct && !(n > 1u && nhCamsShareSpace(t->pair.cam, pc, hit.mask)) && nxMakeRoom(nx, 1u, n * 8u, 0u)) {
                nxPushStripCmd(nx, hit.mask, tpag, parts, n, color, alpha);
                t->seq += n; t->n.draws += n;
                if (seenAdd > 0u) nxMarkSeen(t, hit.place, seenAdd);
                nxMaybeKickStrips(nx, r, n, alpha);
                goto strip_ok;
            }
            if (need == 2 || need == 4) {
                uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
                bool wantRefl = (need == 2);
                bool guarded = !m0bTcReflectFree(hit.keepMode, r) || !nx->curState.plainWorld;
                if (nxEmitReflectStrips(nx, m, r, t->pair.cam, cams, hit.mask, false, wantRefl, guarded,
                                        tpag, parts, n, color, alpha, true)) {
                    t->seq += n; t->n.draws += n;
                    if (seenAdd > 0u) nxMarkSeen(t, hit.place, seenAdd);
                    nxMaybeKickStrips(nx, r, n, alpha);
                    goto strip_ok;
                }
                if ((CtrNeonX_mask & NH_STRIP_V2) != 0 &&
                    nhEmitGuardedStripsSplit(nx, t, m, r, t->pair.cam, cams, hit.mask, false, hit.place,
                                             wantRefl, false, tpag, parts, n, color, alpha, alpha)) {
                    nxMaybeKickStrips(nx, r, n, alpha);
                    goto strip_ok;
                }
                failWhy = 6u;
            }
        }
    }
strip_fail:
    nxCacheUndo(m0bTc, &undo);
    if (nx->logicalArmed != 0u) return CTR_STRIPS_ROUTE;
    if (prof) {
        prof->stripFailWhy[failWhy & 7u]++;
        prof->fStripFalls++;
        prof->syncCallCnt[6]++;
    }
    nx->admSlot = NX_SLOTS + 1u;
    nxSync(nx, why, detail);
    // The run goes on through the cameras' part entry, past our hooks: it can open a stock group, so recording waits
    // for the next synchronous call's read-back (nxAfterSync).
    nx->onApp = 0;
    return 0xFFFFFFFFu;
strip_ok:
    nxLand(landInst);
    if (prof) {
        uint64_t dt = svcGetSystemTick() - st0;
        uint64_t sub = (prof->fKick - kick0) + (prof->fReplay - rep0);
        uint64_t rec = dt > sub ? dt - sub : 0;
        prof->sumStripsRec += rec;
        prof->fStrips += rec;
    }
    return CTR_STRIPS_TAKEN;
}
#endif

// ---[ Frame lifecycle hooks called from ctr_m0b_twocam.inc & ctr_m0b.inc ]---
// Front-table install/relinquish: 0 always, 1 only over a live entry, 2 only over a live entry on an entry frame. The
// sprite, part and line entries are the frame's contract's form (NX_RB_PICK on rbSel, set before the install).
#define NX_FRONT(X)                                                                                                    \
    X(beginView, nxBeginView, 0) X(endView, nxEndView, 0) X(applyProjection, nxApplyProjection, 0)                     \
    X(drawSprite, NX_RB_PICK(nx, nxDrawSprite), 0) X(drawSpritePart, NX_RB_PICK(nx, nxDrawSpritePart), 0)              \
    X(drawSpritePartColor, nxDrawSpritePartColor, 0)                                                                   \
    X(drawSpritePos, nxDrawSpritePos, 0) X(drawRectangle, nxDrawRectangle, 0) X(drawRectangleColor, nxDrawRectangleColor, 0) \
    X(drawLine, NX_RB_PICK(nx, nxDrawLine), 0) X(drawLineColor, nxDrawLineColor, 0) X(drawTriangle, nxDrawTriangle, 0) \
    X(drawTriangleFan, nxDrawTriangleFan, 1) X(drawLines, nxDrawLines, 1) X(drawText, nxDrawText, 0)                    \
    X(drawTextColor, nxDrawTextColor, 0) X(drawTextUI, nxDrawTextUI, 0) X(primitiveEnd, nxPrimitiveEnd, 0)             \
    X(drawVertexBuffer, nxDrawVertexBuffer, 0) X(clearScreen, nxClearScreen, 0) X(drawTile, nxDrawTile, 1)             \
    X(drawSpriteTiled, nxDrawSpriteTiled, 1) X(drawSurface, nxDrawSurface, 0) X(drawSurfaceColor, nxDrawSurfaceColor, 0) \
    X(drawSurfaceTiled, nxDrawSurfaceTiled, 1) X(drawTiledPart, nxDrawTiledPart, 1)                                    \
    X(createSpriteFromSurface, nxCreateSpriteFromSurface, 1) X(surfaceCopy, nxSurfaceCopy, 1)                          \
    X(surfaceGetPixels, nxSurfaceGetPixels, 1) X(flush, nxFlushV, 0) X(setRenderTarget, nxSetRenderTarget, 0)          \
    X(gpuSetBlendMode, nxGpuSetBlendMode, 0) X(gpuSetBlendModeExt, nxGpuSetBlendModeExt, 0)                            \
    X(gpuSetBlendEnable, nxGpuSetBlendEnable, 0) X(gpuSetTexFilter, nxGpuSetTexFilter, 0)                              \
    X(gpuSetAlphaTestEnable, nxGpuSetAlphaTestEnable, 0) X(gpuSetAlphaTestRef, nxGpuSetAlphaTestRef, 0)                \
    X(gpuSetColorWriteEnable, nxGpuSetColorWriteEnable, 0) X(gpuSetFog, nxGpuSetFog, 1) X(setMatrix, nxSetMatrix, 0)   \
    X(gpuGetBlendMode, nxGpuGetBlendMode, 0) X(gpuGetBlendFactors, nxGpuGetBlendFactors, 0)                            \
    X(gpuGetBlendEnable, nxGpuGetBlendEnable, 0) X(gpuGetAlphaTestEnable, nxGpuGetAlphaTestEnable, 0)                  \
    X(gpuGetColorWriteEnable, nxGpuGetColorWriteEnable, 0) X(gpuSetShader, nxGpuSetShader, 1)                          \
    X(gpuResetShader, nxGpuResetShader, 1) X(textureSetStage, nxTextureSetStage, 1)                                    \
    X(shaderSetUniformF, nxShaderSetUniformF, 1) X(shaderSetUniformFArray, nxShaderSetUniformFArray, 1)                \
    X(shaderSetUniformI, nxShaderSetUniformI, 1) X(deleteSprite, nxDeleteSprite, 1)                                    \
    X(surfaceResize, nxSurfaceResize, 1) X(surfaceFree, nxSurfaceFree, 1) X(surfaceSetPixels, nxSurfaceSetPixels, 1)    \
    X(surfaceUploadPixels, nxSurfaceUploadPixels, 1) X(rectOutsideView, nxRectOutsideView, 2)

// Why a frame stays the cameras' stock one (nxBeginFrame; NxStats.declined): a retained row (m0bRetainOn's rule) or
// game over's room (CtrNeonX_roomAdmits). NX_DECLINES: the frame may be recorded.
enum { NX_DECLINE_RETAIN, NX_DECLINE_ROOM, NX_DECLINES };
_Static_assert(NX_DECLINES <= sizeof(((NxStats*) 0)->declined) / sizeof(uint32_t), "declined holds every class");
static void nxSayDecline(NxState* nx, const M0b* m, uint32_t why);
static NX_M0B_CODE uint32_t nxDecline(const M0b* m, const Renderer* r) {
    if (__builtin_expect(m->retainRow != COMPOSE_PACK_NONE && m0bRuleRetainPhase(&m->retain) != M0B_RETAIN_RETIRED, 0))
        return NX_DECLINE_RETAIN;
    if (__builtin_expect(!CtrNeonX_roomAdmits(r), 0)) return NX_DECLINE_ROOM;
    return NX_DECLINES;
}

// The frame gate for a scene with declared observers (m0bTcFrame, before any camera take; H3). The camera route
// commits nothing for the composer's observers, so such a frame is the cameras' only when Neon-X records it (its state
// allocated, its bit, nxDecline's rules) and every observer is answered without the frame's commits: each one a
// Step-time reader (Compose_observerAtStep) and every panel those reads can take, WHEN templates included, the Top
// alone (Compose_stepPossiblePanels), which is m0bOmegaStepCapture's native copy of the application image. A Draw-time
// or undeclared reader, a Bottom alternative, a mixed set or no interval: false, the stock refusal (the composer).
static NX_M0B_COLD bool nxTakesObservers(const M0b* m, const Bs* bs) {
    if ((CtrNeonX_mask & NX_OBS_UNBLOCK) == 0 || (CtrNeonX_mask & NX_DEFER_2PASS) == 0) return false;
    NxState* nx = nxEnsure();
    if (nx == nullptr || bs == nullptr || bs->renderer == nullptr) return false;
    const ComposeFrame* f = &m->frame;
    if (f->interval == nullptr || !m->admitted || !m->composed) return false;
    bool allStep = true;
    bool anyStep = false;
    for (uint32_t i = 0; f->observerCount > i; i++) {
        if (Compose_observerAtStep(f, i)) anyStep = true;
        else allStep = false;
    }
    if (allStep) {
        if (Compose_stepPossiblePanels(f->interval) != (1u << CTR_PLACE_TOP)) return false;
        if (nxDecline(m, bs->renderer) != NX_DECLINES) return false;
        nx->stats.obsFrames++;
        return true;
    }
    if (nxReadbackMode == NX_RB_OFF || anyStep) return false;
    if (m0bGr.open || nxDecline(m, bs->renderer) != NX_DECLINES) return false;
    uint32_t ready = CtrNeonX_logicalTargetReady(bs->renderer);
    if (ready != NX_REPLAY_OK) {
        nx->rbSlice2Refused++;
        nxSayRbRefuse(nx, m, ready);
        return false;
    }
    nx->rbSlice2Ok++;
    nx->stats.obsFrames++;
    return true;
}

// The cameras' own table for `bs` (the exact synchronous handlers): under Neon-X's entries in a frame it records
// (nxBeginFrame's copy, where the scoped sprite client goes in), else the front table itself.
static __attribute__((used, noipa)) NX_M0B_CODE RendererVtable* nxCamTable(const Bs* bs) {
    NxState* nx = nxState;
    return nx != nullptr && nx->active && nx->bs == bs ? &nx->prevTc : (RendererVtable*) &bs->outer;
}

// A camera fall in a frame Neon-X records (m0bTcFall, before the full entries go back): the work recorded so far is
// drawn first, in order, under the target and state it was recorded under; then every front entry Neon-X put in and
// still holds goes back to the cameras' own (an entry a hook has put in front since keeps its place, and finds
// Neon-X's under it passing every call on), and the recorder is off for the rest of the frame.
static NX_M0B_COLD void nxRelinquish(Bs* bs) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active || nx->bs != bs) return;
    nx->logicalArmed = 0u;
    nx->rbFrame = 0u;
    nx->capturedN = 0u;
    nxFlushNowEx(nx, false, 0, false);
    RendererVtable* o = &bs->outer;
    const RendererVtable* p = &nx->prevTc;
#define NX_GIVE(field, fn, opt) if (o->field == fn) o->field = p->field;
    NX_FRONT(NX_GIVE)
#undef NX_GIVE
    nx->active = 0;
    nx->inView = 0;
    nx->stats.relinquished++;
}

// A draw the cameras' frame makes straight through its full entries while Neon-X records (Hyper Goner's added ray
// segment, m0bTcHgSeg; M3): before it (after false) the work recorded so far is drawn, since it was called first;
// after it, what the draw left is read back (nxAfterSync).
static NX_M0B_COLD void nxDirect(Renderer* r, bool after) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active) return;
    if (after) nxAfterSync(nx, r);
    else nxFlushNow(nx, true, 0);
}

// The entrant selector: the objects the composer answers per draw in a frame
// with entrant rows (compose.c entrySite): an entrant's while its scope probe is sampled and nonzero
// (Compose_entryScopes), and the reaction objects the caller's flight names (reactRow's list, a set). Without entrant
// rows, none: the canonical off. A rule kept while an object's draws were the table's must not answer once they are the
// composer's, nor may the stock caches keep an answer of either side, so a change of the selector, either way, ends the
// rules' lifetime (sigValid: nxSyncRuleTable's own rebuild, which the stock adapter's generation follows) at the camera
// frame that sees it, before its first lookup. It holds the selector of the last camera frame that synchronised the rules:
// a frame no camera drew in between learned nothing. Each admission resets it (nxAdmitted). A frame without entrant rows
// under the canonical off reads entryRows and `live` only.
typedef struct {
    uint64_t scopes;                    // Compose_entryScopes
    uint16_t react[COMPOSE_MAX_REACTS]; // the first reactN reaction objects
    uint8_t  reactN;
    uint8_t  live;                      // not the canonical off: a scope or a reaction object
} NxEntrySel;
static NxEntrySel nxEntrySel __attribute__((section(".bss.neonx")));

NX_M0B_INL bool nxReactsIn(const uint16_t* a, uint32_t an, const uint16_t* b, uint32_t bn) {
    for (uint32_t i = 0; i < an; i++) {
        bool in = false;
        for (uint32_t k = 0; k < bn; k++) in |= a[i] == b[k];
        if (!in) return false;
    }
    return true;
}

static NX_M0B_COLD void nxEntrySelect(NxState* nx, const ComposeFrame* f) {
    NxEntrySel now;
    memset(&now, 0, sizeof now);
    if (f->entryRows != 0) {
        now.scopes = Compose_entryScopes(f);
        now.reactN = f->reactCount < COMPOSE_MAX_REACTS ? f->reactCount : COMPOSE_MAX_REACTS;
        memcpy(now.react, f->reactObjects, now.reactN * sizeof(uint16_t));
        now.live = now.scopes != 0 || now.reactN != 0;
    }
    NxEntrySel* was = &nxEntrySel;
    if (now.scopes == was->scopes && nxReactsIn(now.react, now.reactN, was->react, was->reactN) &&
        nxReactsIn(was->react, was->reactN, now.react, now.reactN))
        return;
    *was = now;
    nx->sigValid = 0;
}

#ifdef M0B_TC_ID
// A cold identity ask moves the first recorder allocation forward to camera certification.
// Consume a failure at its original slot; the next normal attempt still runs. The failure is its frame's alone:
// nxIdAsk, ahead of every camera frame's nxFrameEnsure (m0bTcFrame), drops one a refused frame left unconsumed.
static bool nxIdAllocFailed TWOCAM_BSS;
NX_M0B_INL NxState* nxFrameEnsure(void) {
    if (nxState != nullptr) return nxState;
    if (!nxIdAllocFailed) return nxEnsure();
    nxIdAllocFailed = false;
    return nullptr;
}
#else
#define nxFrameEnsure nxEnsure
#endif

static NX_M0B_COLD bool nxShouldBumpCacheGen(const M0b* m, const M0bTc* t) {
    if ((CtrNeonX_mask & NX_OBJ_PERSIST) == 0) return true;
    NxState* nx = nxFrameEnsure();
    if (nx == nullptr) return true;
    if (__builtin_expect((m->frame.entryRows | nxEntrySel.live) != 0, 0)) nxEntrySelect(nx, &m->frame);
    return nxSyncRuleTable(nx, m, t) || t->cacheGen == 0;
}

// At the Draw boundary, invalidate every font verdict and captured Crisp run together, even for
// a font absent during the settings change. No draw's participation is needed to advance the generation.
NX_M0B_INL void nxFontSettings(NxState* nx, RendererVtable* inner, uint32_t keys, uint32_t smoothing) {
    if (nx->inner != inner || nx->fontKeys != keys || nx->fontSmoothing != smoothing) {
        nx->fontKeys = keys;
        nx->fontSmoothing = smoothing;
        nx->fontGen++;
        if (nx->fontGen == 0u) nx->fontGen = 1u;
    }
    nx->inner = inner;
}

#ifdef M0B_TC_ID
// ---[ The quick laser fight's identity frames (Old's builds) ]---
// m0bTcFrame's ask of the specials (twocamspec.h, TwoCamSpec_identity) for the next frame hook, made right before it.
// Asked only for a frame of R147's quick flight as the composer admitted it (z_battlesplit.c bsQuickIdScope: this
// admission's state and generation, room 147's state of BS_ROOM_SCENE, its live quick latch, the generic entry's row
// on Top, the game on top) that every later step gives to the identity once the specials take it, so that the take is
// the frame's one owner decision and nothing after it refuses (nxBeginFrame, TwoCamSpec_identityTaken): Neon-X's state
// ready before taking the camera and the frame past nxBeginFrame's early ends (deferral and no zero-special arm, which clears the draw
// hook; nxDecline's rules, which read the battle state and the room alone, unchanged until then), no group run open,
// and H2. The specials refuse the rest (the composer's whole frame, one camera at its panel's identity, no observers,
// groups, entrant or reaction rows or native strike); a frame not asked or refused is the stock one, recorded.
static NX_M0B_COLD bool nxIdPrepare(void) {
    NxState* nx = nxEnsure();
    nxIdAllocFailed = nx == nullptr;
    if (nx == nullptr) return false;
#ifndef CTRPORT_M0B_T1
    nx->entryStats.idAsked++;
#endif
    return true;
}

static NX_M0B_COLD void nxIdAsk(const M0b* m, const Bs* bs) {
    nxIdAllocFailed = false;
    uint32_t mask = CtrNeonX_mask;
    bool ask = bsQuickIdScope(m, bs) && (mask & NX_DEFER_2PASS) != 0 && (mask & NX_ZERO_SPECIAL) == 0 &&
               nxDecline(m, bs->renderer) == NX_DECLINES && !m0bGr.open && M0B_TC_H2;
    if (ask && nxState == nullptr) {
        TwoCamSpec_identityWhen(nxIdPrepare);
        return;
    }
    TwoCamSpec_identity(ask);
#ifndef CTRPORT_M0B_T1
    if (ask) nxState->entryStats.idAsked++; // (lab and -pt forms: their report alone reads it)
#endif
}
#endif
static NX_M0B_COLD void nxBeginFrame(M0bTc* t, M0b* m, Bs* bs, RendererVtable* o) {
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    if (CtrSmoothWriter_cameraFrame != nullptr) CtrSmoothWriter_cameraFrame(bs->renderer); // (recorded or declined)
#endif
    uint32_t mask = CtrNeonX_mask;
    if (mask == 0) {
        if (nxState != nullptr) nxState->active = 0;
        return;
    }
    NxState* nx = nxFrameEnsure();
    if (nx == nullptr) return;
    NxProf* prof = nhProfEnsure(nx, mask);
    if (prof != nullptr) {
        prof->tBeginFrame = svcGetSystemTick();
        prof->tBeginView = 0;
        prof->tEndView = 0;
        if (bs->renderer != nullptr) prof->dw = bs->renderer->dataWin;
    }
    nx->stats.mask = mask;
    nx->stats.frames++;
    nx->active = 0;
    nx->rbSel = 0u;
    nx->strikeScene = Compose_intervalNativeStrike(m->frame.interval);
    if (nx->saidGen != m->battle.gen) {
        nx->said = 0;
        nx->saidGen = m->battle.gen;
        nx->rbSaidRefuse = 0u;
        nx->rbSaidFault = 0u;
        nx->rbForcedDone = 0u;
    }
    if ((mask & NX_ZERO_SPECIAL) != 0) {
        t->pair.drawHookOn = 0;
    }
    if ((mask & NX_OBJ_PERSIST) != 0) {
        (void) nxSyncRuleTable(nx, m, t);
    }
    if ((mask & NX_DEFER_2PASS) == 0) return;
    uint32_t decline = nxDecline(m, bs->renderer);
    if (__builtin_expect(decline != NX_DECLINES, 0)) {
        nx->stats.declined[decline]++;
        if ((nx->said >> (16u + decline) & 1u) == 0) nxSayDecline(nx, m, decline);
        return;
    }

    nx->prevTc = *o;
    nx->bs = bs;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    nxFontSettings(nx, bs->inner, CtrSc_stKeys, (uint32_t) CtrRenderer_getDisplay(bs->renderer).smoothing);
#else
    nxFontSettings(nx, bs->inner, 0u, 0u);
#endif
    nx->renderer = bs->renderer;
    nx->termFast = (CtrAsr_spikeOff & NH_R8_REC_FAST) == 0u && bs->renderer != nullptr
                   ? CtrNeonX_termFastCtx(bs->renderer) : nullptr;
    nx->allMask = t->mask;
    uint8_t tm = 0, bm = 0;
    uint32_t cn = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    if ((mask & NX_ZERO_SPECIAL) != 0) {
        uint8_t dedup = 0;
        for (uint32_t i = 0; i < cn; i++) {
            const TwoCamCamera* ci = &t->pair.cam[i];
            if (!ci->on || (t->mask >> i & 1u) == 0) continue;
            bool dup = false;
            for (uint32_t j = 0; j < i; j++) {
                if ((dedup >> j & 1u) == 0) continue;
                const TwoCamCamera* cj = &t->pair.cam[j];
                if (ci->panel == cj->panel && ci->dx == cj->dx && ci->dy == cj->dy &&
                    memcmp(ci->clip, cj->clip, sizeof(ci->clip)) == 0) { dup = true; break; }
            }
            if (!dup) dedup |= (uint8_t) (1u << i);
        }
        if (dedup != 0) nx->allMask = dedup;
    }
    for (uint32_t i = 0; i < cn; i++) {
        if (!t->pair.cam[i].on) continue;
        if (t->pair.cam[i].panel == TWOCAM_PANEL_BOTTOM) bm |= (uint8_t) (1u << i);
        else tm |= (uint8_t) (1u << i);
    }
    nx->topMask = tm;
    nx->botMask = bm;
    nx->cmdN = 0;
    nx->retireN = 0;
    nx->auxN = 0;
    nx->textN = 0;
    nx->extraCamN = 0;
    nx->customSetN = 0;
    memset(&nx->term, 0, sizeof(nx->term));
    nx->fillPanels = 0;
    nx->glyphBaseIn = 0;
    nx->hasCustom = 0;
    nx->hasGroup = 0;
    nx->hasOpaqueCover = 0;
    nx->grpOpen = 0;
    nx->grpClosed = 0;
    nx->grpMask = 0;
    nx->useBuckets = (mask & NH_BUCKETS) != 0 ? 1u : 0u;
    if (nx->useBuckets) {
        for (uint32_t b = 0; b < NX_BUCKETS_N; b++) nx->bucketN[b] = 0;
    }
    nx->sliceGen++;
    if (__builtin_expect(nx->sliceGen == 0, 0)) {
        nx->sliceGen = 1;
    }
    if (__builtin_expect(nx->sliceGen == 1u || nx->sliceGen == 0x80000000u, 0)) {
        memset(nx->admitItem, 0, sizeof(nx->admitItem));
    }
    nx->inView = 0;
    nx->onApp = 0;
    nx->inFlush = 0;
    nx->beganPrimary = 0;
    nx->omegaClearColor = 0u;
    nx->entryOn = 0u;
    nx->entryCullReady = 0u;
    nx->entryCullOk = 0u;
    nx->tileRunOpen = 0u;
    if (__builtin_expect(nxEntryGenOk != 0u && nxEntryGen == m->battle.gen &&
                         nxEntryRoom == m->battle.room && nxEntryGroup == m->battle.group &&
                         m->frame.route == COMPOSE_ROUTE_COMPOSED &&
                         m->frame.observersRuntime == 0u &&
                         m->frame.groupCount == 0u &&
                         m->frame.panels == 3u, 0)) {
        nx->entryStats.framesOpp++;
        if (nxEntryOff == 0u) {
            nx->entryOn = 1u;
            nx->entryStats.framesOn++;
            nhEntryBuildCull(nx, m, t);
        }
    }
#ifdef M0B_TC_ID
    // The identity's frame (asked by nxIdAsk, taken by the specials; ctr_m0b_twocam.inc m0bTcIdPart): the frame's one
    // decision, made with the frame begun as any other and the ordinary entry's gate above as it was (it never admits
    // the quick flight: nxEntryNoteAdmit excludes its group, BS_ROOM_SCENE). Left to the cameras' own entries,
    // unrecorded (neonx-identity says it): nothing below is armed and Neon-X's entries are not taken.
    if (__builtin_expect(TwoCamSpec_identityTaken(), 0)) {
#ifndef CTRPORT_M0B_T1
        nx->entryStats.idTaken++;
#endif
        m0bTcIdCertify(t, o);
        return;
    }
#endif
    nx->rbFrame = 0u;
    nx->logicalArmed = 0u;
    nx->logicalCleared = 0u;
    nx->logicalMaterialized = 0u;
    nx->logicalFault = 0u;
    nx->capturedN = 0u;
    if (nx->logicalSkipDirty != 0u) {
        memset(nx->logicalSkip, 0, sizeof(nx->logicalSkip));
        nx->logicalSkipDirty = 0u;
    }
    if (m->frame.observerCount != 0u && nxReadbackMode != NX_RB_OFF) {
        bool anyDrawObs = false;
        for (uint32_t oi = 0; oi < m->frame.observerCount; oi++) {
            if (!Compose_observerAtStep(&m->frame, oi)) { anyDrawObs = true; break; }
        }
        if (anyDrawObs) {
            nx->rbFrame = 1u;
            nx->rbFrames++;
            nxRbEnsureReaders(nx, m, bs->renderer);
            bool anyLive = (nx->rbReaderN == 0u);
            const Runner* runner = bs->renderer != nullptr ? bs->renderer->runner : nullptr;
            if (!anyLive && runner != nullptr) {
                for (uint32_t k = 0; k < nx->rbReaderN; k++) {
                    if (m0bAnyLive(runner, nx->rbReaders[k]) != 0u) { anyLive = true; break; }
                }
            }
            if (anyLive) {
                nx->logicalArmed = 1u;
                nx->rbReaderFrames++;
            }
        }
    }
    nx->rbSel = nx->logicalArmed; // (the frame's contract: entries below, helpers and drains until the next admission)
    nx->active = 1;

#define NX_TAKE(field, fn, opt) if (!(opt) || (o->field != nullptr && ((opt) != 2 || nx->entryOn))) o->field = fn;
    NX_FRONT(NX_TAKE)
#undef NX_TAKE
}

#undef nxFrameEnsure

static NX_M0B_COLD void nxEndFrame(void) {
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active) return;
    nx->logicalArmed = 0u;
    nx->capturedN = 0u;
    if (nx->cmdN != 0) nxFlushNowEx(nx, false, 0, false);
    if (nx->prof != nullptr && nx->prof->tEndView != 0) {
        nx->prof->sumPostView += svcGetSystemTick() - nx->prof->tEndView;
        nx->prof->tEndView = 0;
    }
    nx->inView = 0;
    nx->rbFrame = 0u;
    nx->active = 0;
}

extern uint64_t CtrNeonX_profPreNs, CtrNeonX_profPostNs, CtrNeonX_profGuiNs;
static uint64_t nhM0bTicks[6] __attribute__((section(".bss.neonx"))); // exc, samp, cf, bk, tc, done
static uint32_t nhM0bCfHit __attribute__((section(".bss.neonx")));
static uint32_t nhM0bCfMiss __attribute__((section(".bss.neonx")));

typedef struct {
    const ComposeInterval* interval;
    uint32_t               lastEpoch;
    uint32_t               probeCount;
    ComposeSettings        settings;
    ComposeLatch           latch;
    uint32_t               pVersion;
    float                  viewX, viewY, viewW, viewH;
    uint32_t               pFault;
    uint64_t               pHave;
    float                  pVal[COMPOSE_MAX_PROBES];
    uint32_t               pInst[COMPOSE_MAX_PROBES];
} NhCfCache;
static NhCfCache nhCfCache __attribute__((section(".bss.neonx")));

static NX_M0B_COLD void nhComposeFrameCached(M0b* m, uint32_t epoch) {
    const ComposeInterval* iv = m->admission.interval;
    const ComposeSettings* st = &m->settings;
    const ComposeProbes* pr = &m->probes;
    const ComposeLatch* la = &m->latch;
    ComposeFrame* out = &m->frame;
    if ((CtrNeonX_mask & NH_RULE_V3) != 0u && iv != nullptr) {
        uint32_t pc = m->admission.probeCount < COMPOSE_MAX_PROBES ? m->admission.probeCount : COMPOSE_MAX_PROBES;
        if (epoch > 1u && out->epoch == epoch - 1u && out->epoch == nhCfCache.lastEpoch &&
            nhCfCache.interval == iv && nhCfCache.probeCount == pc &&
            out->interval == iv && out->status == COMPOSE_FRAME_OK && out->route == COMPOSE_ROUTE_COMPOSED &&
            nhCfCache.pVersion == pr->version && nhCfCache.pFault == pr->fault && nhCfCache.pHave == pr->have &&
            memcmp(&nhCfCache.viewX, &pr->viewX, 4u * sizeof(float)) == 0 &&
            memcmp(&nhCfCache.settings, st, sizeof(*st)) == 0 &&
            memcmp(&nhCfCache.latch, la, sizeof(*la)) == 0 &&
            (pc == 0u || (memcmp(nhCfCache.pVal, pr->value, pc * sizeof(float)) == 0 &&
                          memcmp(nhCfCache.pInst, pr->instance, pc * sizeof(uint32_t)) == 0))) {
            out->epoch = epoch;
            out->next.epoch = epoch;
            out->readInk = nullptr;
            nhCfCache.lastEpoch = epoch;
            nhM0bCfHit++;
            return;
        }
        Compose_frame(iv, st, pr, la, epoch, out);
        nhM0bCfMiss++;
        if (out->status == COMPOSE_FRAME_OK && out->route == COMPOSE_ROUTE_COMPOSED) {
            nhCfCache.interval = iv;
            nhCfCache.lastEpoch = epoch;
            nhCfCache.probeCount = pc;
            nhCfCache.settings = *st;
            nhCfCache.latch = *la;
            nhCfCache.pVersion = pr->version;
            nhCfCache.viewX = pr->viewX; nhCfCache.viewY = pr->viewY;
            nhCfCache.viewW = pr->viewW; nhCfCache.viewH = pr->viewH;
            nhCfCache.pFault = pr->fault;
            nhCfCache.pHave = pr->have;
            if (pc > 0u) {
                memcpy(nhCfCache.pVal, pr->value, pc * sizeof(float));
                memcpy(nhCfCache.pInst, pr->instance, pc * sizeof(uint32_t));
            }
        } else {
            nhCfCache.lastEpoch = 0u;
        }
        return;
    }
    nhCfCache.lastEpoch = 0u;
    Compose_frame(iv, st, pr, la, epoch, out);
}

// m0bAdmit's, at every admission before any return: what Neon-X learned under the admission before ends
// here, before the block it may reuse is admitted again and before anything kept is read. The rules and the place map
// (nxSyncRuleTable rebuilds them at the next camera frame, and the stock caches' generation steps with them), the
// entrant selector, and the frame cache, whose interval and epochs a new admission can repeat. No allocation: without
// the state no rule is kept.
static NX_M0B_COLD void nxAdmitted(void) {
    nhCfCache.lastEpoch = 0u;
    memset(&nxEntrySel, 0, sizeof nxEntrySel);
    if (nxState != nullptr) nxState->sigValid = 0;
}

static void nxReportSyncs(const NxStats* s, int16_t room, int16_t group);
#if defined(M0B_FAST_AS) && !defined(CTRPORT_M0B_T1)
static void nxUtkwReport(int16_t room, int16_t group);
#endif

// The file's log lines from here on. In the release form each is a T1 code named by its file and line
// (tools/compose/t1_codes.py), so they are
// numbered from here whatever moves above.
static NX_M0B_COLD void nxSayNoState(void) {
    static bool said;
    if (said) return;
    said = true;
    logError("neonx: UNEXPECTED %u B state not allocated: Split frames stay on the cameras' stock path\n",
             (unsigned) sizeof(NxState));
}

static NX_M0B_COLD const char* nhObjName(const DataWin* dw, uint32_t obj) {
    if (dw != nullptr && dw->objt.objects != nullptr && obj < dw->objt.count && dw->objt.objects[obj].name != nullptr) {
        return dw->objt.objects[obj].name;
    }
    return "site";
}

static NX_M0B_COLD void nhProfReport(NxProf* p, int16_t room, int16_t group) {
    if (p == nullptr || p->frames == 0) return;
    double inv = 1.0 / ((double) p->frames * (double) CPU_TICKS_PER_MSEC);
    double invT = 1.0 / (double) CPU_TICKS_PER_MSEC;
    double viewMs = (double) p->sumView * inv;
    double acct = (double) (p->sumRecHit + p->sumRecMissSpr + p->sumRecMissOth +
                            p->sumSyncFlush + p->sumSyncPrev + p->sumStripsRec +
                            p->sumStripsKick + p->sumReplay) * inv;
    double gmlMs = viewMs - acct;
    double invNs = 1.0 / ((double) p->frames * 1.0e6);
    double dPreMs = (double) CtrNeonX_profPreNs * invNs;
    double dPostMs = (double) CtrNeonX_profPostNs * invNs;
    double dGuiMs = (double) CtrNeonX_profGuiNs * invNs;
    CtrNeonX_profPreNs = CtrNeonX_profPostNs = CtrNeonX_profGuiNs = 0;
    logInfo("neonh-prof: r%d g%d n=%u | dPre=%.2f pre=%.2f view=%.2f post=%.2f dPost=%.2f dGui=%.2f | gml=%.2f recHit=%.2f missSpr=%.2f missOth=%.2f syncFl=%.2f syncPr=%.2f strRec=%.2f strKick=%.2f replay=%.2f ms/f\n",
            (int) room, (int) group, (unsigned) p->frames,
            dPreMs, (double) p->sumPreView * inv, viewMs, (double) p->sumPostView * inv, dPostMs, dGuiMs,
            gmlMs, (double) p->sumRecHit * inv, (double) p->sumRecMissSpr * inv, (double) p->sumRecMissOth * inv,
            (double) p->sumSyncFlush * inv, (double) p->sumSyncPrev * inv,
            (double) p->sumStripsRec * inv, (double) p->sumStripsKick * inv, (double) p->sumReplay * inv);
    logInfo("neonh-m0b: r%d g%d | exc=%.2f samp=%.2f cf=%.2f bk=%.2f tc=%.2f done=%.2f ms/f | cfHit=%u cfMiss=%u\n",
            (int) room, (int) group,
            (double) nhM0bTicks[0] * inv, (double) nhM0bTicks[1] * inv, (double) nhM0bTicks[2] * inv,
            (double) nhM0bTicks[3] * inv, (double) nhM0bTicks[4] * inv, (double) nhM0bTicks[5] * inv,
            (unsigned) nhM0bCfHit, (unsigned) nhM0bCfMiss);
    memset(nhM0bTicks, 0, sizeof(nhM0bTicks));
    nhM0bCfHit = nhM0bCfMiss = 0u;
    const NxReplayProf* rp = &p->rep;
    logInfo("neonh-rep: r%d g%d | prep=%.2f fSpr=%.2f fRect=%.2f fPart=%.2f fBat=%.2f fStr=%.2f fTxt=%.2f fLn=%.2f (in: flush=%.2f bind=%.2f) | sSpr=%.2f sTxt=%.2f sOth=%.2f ms/f\n",
            (int) room, (int) group,
            (double) rp->tPrep * inv, (double) rp->tFastSpr * inv, (double) rp->tFastRect * inv,
            (double) rp->tFastPart * inv, (double) rp->tFastBatch * inv, (double) rp->tFastStrip * inv,
            (double) rp->tFastText * inv, (double) rp->tFastLine * inv,
            (double) rp->tFlush * inv, (double) rp->tBindCam * inv,
            (double) rp->tSlowSpr * inv, (double) rp->tSlowText * inv, (double) rp->tSlowOther * inv);
    logInfo("neonh-cnt: r%d g%d | flush(pica=%u slow=%u) bind(hit=%u set=%u) tpag(hit=%u miss=%u) txt(f=%u s=%u) ln(f=%u s=%u) | stripFail=%u,%u,%u,%u,%u,%u,%u,%u(sf6=%u,%u,%u,%u) | syncCall=%u,%u,%u,%u,%u,%u,%u,%u | missCall=%u,%u,%u,%u,%u,%u,%u,%u\n",
            (int) room, (int) group,
            (unsigned) rp->cFlushPica, (unsigned) rp->cFlushSlow,
            (unsigned) rp->cBindHit, (unsigned) rp->cBindSet,
            (unsigned) rp->cTpagHit, (unsigned) rp->cTpagMiss,
            (unsigned) rp->cTextFast, (unsigned) rp->cTextSlow,
            (unsigned) rp->cLineFast, (unsigned) rp->cLineSlow,
            (unsigned) p->stripFailWhy[0], (unsigned) p->stripFailWhy[1], (unsigned) p->stripFailWhy[2], (unsigned) p->stripFailWhy[3],
            (unsigned) p->stripFailWhy[4], (unsigned) p->stripFailWhy[5], (unsigned) p->stripFailWhy[6], (unsigned) p->stripFailWhy[7],
            (unsigned) p->stripFail6Sub[0], (unsigned) p->stripFail6Sub[1], (unsigned) p->stripFail6Sub[2], (unsigned) p->stripFail6Sub[3],
            (unsigned) p->syncCallCnt[0], (unsigned) p->syncCallCnt[1], (unsigned) p->syncCallCnt[2], (unsigned) p->syncCallCnt[3],
            (unsigned) p->syncCallCnt[4], (unsigned) p->syncCallCnt[5], (unsigned) p->syncCallCnt[6], (unsigned) p->syncCallCnt[7],
            (unsigned) p->missCallCnt[0], (unsigned) p->missCallCnt[1], (unsigned) p->missCallCnt[2], (unsigned) p->missCallCnt[3],
            (unsigned) p->missCallCnt[4], (unsigned) p->missCallCnt[5], (unsigned) p->missCallCnt[6], (unsigned) p->missCallCnt[7]);
    if (p->pmuActive == 1) {
        double nf = (double) p->frames;
        logInfo("neonh-pmu: r%d g%d ev=(%u,%u) | view cyc=%.0f ev0=%.0f ev1=%.0f | replay cyc=%.0f ev0=%.0f ev1=%.0f (/f)\n",
                (int) room, (int) group, (unsigned) p->ev0, (unsigned) p->ev1,
                (double) p->sumViewCyc / nf, (double) p->sumViewEv0 / nf, (double) p->sumViewEv1 / nf,
                (double) p->sumRepCyc / nf, (double) p->sumRepEv0 / nf, (double) p->sumRepEv1 / nf);
    }
    const NhSpikeRec* w = &p->worst;
    if (w->tView > 0) {
        double wt = (double) w->tView * invT;
        double wg = wt - (double) (w->tRecHit + w->tRecMiss + w->tSync + w->tStrips + w->tKick + w->tReplay) * invT;
        logInfo("neonh-worst: r%d g%d f=%d view=%.2f gml=%.2f hit=%.2f miss=%.2f(%u) sync=%.2f(%u) str=%.2f(fall=%u) kick=%.2f rep=%.2f cmds=%u\n",
                (int) room, (int) group, (int) w->gameFrame, wt, wg,
                (double) w->tRecHit * invT, (double) w->tRecMiss * invT, (unsigned) w->misses,
                (double) w->tSync * invT, (unsigned) w->syncs,
                (double) w->tStrips * invT, (unsigned) w->stripFalls,
                (double) w->tKick * invT, (double) w->tReplay * invT, (unsigned) w->cmds);
    }
    for (uint32_t k = 0; k < p->spikeN && k < 6u; k++) {
        const NhSpikeRec* s = &p->spikes[k];
        double st = (double) s->tView * invT;
        double sg = st - (double) (s->tRecHit + s->tRecMiss + s->tSync + s->tStrips + s->tKick + s->tReplay) * invT;
        logInfo("neonh-spike[%u]: f=%d view=%.2f gml=%.2f miss=%.2f(%u) sync=%.2f(%u) str=%.2f(fall=%u) rep=%.2f cmds=%u\n",
                (unsigned) k, (int) s->gameFrame, st, sg,
                (double) s->tRecMiss * invT, (unsigned) s->misses,
                (double) s->tSync * invT, (unsigned) s->syncs,
                (double) s->tStrips * invT, (unsigned) s->stripFalls,
                (double) s->tReplay * invT, (unsigned) s->cmds);
    }
    // Top 6 objects by rule miss count and top 6 by sync ticks.
    for (uint32_t r = 0; r < 6u; r++) {
        uint32_t best = 0xFFFFFFFFu, bv = 0;
        for (uint32_t o = 0; o < NX_MAX_OBJS; o++) {
            if (p->objMiss[o] > bv) { bv = p->objMiss[o]; best = o; }
        }
        if (best == 0xFFFFFFFFu || bv < 10u) break;
        logInfo("neonh-topmiss[%u]: r%d g%d obj=%u(%s) misses=%u\n",
                (unsigned) r, (int) room, (int) group, (unsigned) best, nhObjName(p->dw, best), (unsigned) bv);
        p->objMiss[best] = 0;
    }
    for (uint32_t r = 0; r < 6u; r++) {
        uint32_t best = 0xFFFFFFFFu; uint64_t bv = 0;
        for (uint32_t o = 0; o < NX_MAX_OBJS; o++) {
            if (p->objSyncTicks[o] > bv) { bv = p->objSyncTicks[o]; best = o; }
        }
        if (best == 0xFFFFFFFFu || bv == 0) break;
        logInfo("neonh-topsync[%u]: r%d g%d obj=%u(%s) cnt=%u tot=%.1fms\n",
                (unsigned) r, (int) room, (int) group, (unsigned) best, nhObjName(p->dw, best),
                (unsigned) p->objSyncCnt[best], (double) bv * invT);
        p->objSyncTicks[best] = 0;
    }
    logInfo("neonh-slowop: r%d g%d spr=%u part=%u rect=%u rcol=%u ln=%u tri=%u txt=%u tcol=%u bat=%u str=%u fan=%u\n",
            (int) room, (int) group,
            (unsigned) rp->cSlowOp[NX_OP_SPRITE], (unsigned) rp->cSlowOp[NX_OP_SPRITE_PART],
            (unsigned) rp->cSlowOp[NX_OP_RECT], (unsigned) rp->cSlowOp[NX_OP_RECT_COLOR],
            (unsigned) rp->cSlowOp[NX_OP_LINE], (unsigned) rp->cSlowOp[NX_OP_TRIANGLE],
            (unsigned) rp->cSlowOp[NX_OP_TEXT], (unsigned) rp->cSlowOp[NX_OP_TEXT_COLOR],
            (unsigned) rp->cSlowOp[NX_OP_PLAIN_BATCH], (unsigned) rp->cSlowOp[NX_OP_STRIPS],
            (unsigned) rp->cSlowOp[NX_OP_TRIFAN]);
    int8_t keepAct = p->pmuActive; uint8_t ke0 = p->ev0, ke1 = p->ev1; DataWin* kdw = p->dw;
    memset(p, 0, sizeof(*p));
    p->pmuActive = keepAct; p->ev0 = ke0; p->ev1 = ke1; p->dw = kdw;
}

static NX_M0B_COLD void nxReport(int16_t room, int16_t group) {
#if defined(M0B_FAST_AS) && !defined(CTRPORT_M0B_T1)
    nxUtkwReport(room, group);
#endif
    NxState* nx = nxState;
    if (nx == nullptr) return;
    nxStrikeReport(nx); // also report refusals with general statistics disabled
    const NxStats* s = &nx->stats;
    if (s->frames == 0) return;
    logInfo("neonx: room %d group %d mask=%u frames=%u obs=%u replays=%u sync=%u(w=%u,%u,%u,%u,%u,%u,%u,%u admit=%u,%u,%u,%u,%u,%u,%u,%u) dec=%u,%u rel=%u cmds=%u(max=%u) "
            "fast(spr=%u tile=%u cul=%u rect=%u part=%u bat=%u bq=%u fl=%u) "
            "fall(smt=%u fine=%u sym=%u tile=%u st=%u) "
            "rule(hit=%u miss=%u reb=%u cust=%u rep=%u fill=%u)\n",
            (int) room, (int) group, (unsigned) s->mask, (unsigned) s->frames, (unsigned) s->obsFrames,
            (unsigned) s->replays, (unsigned) s->syncFlushes,
            (unsigned) s->syncWhy[0], (unsigned) s->syncWhy[1], (unsigned) s->syncWhy[2], (unsigned) s->syncWhy[3],
            (unsigned) s->syncWhy[4], (unsigned) s->syncWhy[5], (unsigned) s->syncWhy[6], (unsigned) s->syncWhy[7], (unsigned) s->syncWhy[8], (unsigned) s->syncWhy[9], (unsigned) s->syncWhy[10], (unsigned) s->syncWhy[11], (unsigned) s->syncWhy[12], (unsigned) s->syncWhy[13], (unsigned) s->syncWhy[14], (unsigned) s->syncWhy[15], (unsigned) s->declined[0], (unsigned) s->declined[1], (unsigned) s->relinquished,
            (unsigned) s->cmdsTotal, (unsigned) s->cmdsMax,
            (unsigned) s->fastSprites, (unsigned) s->fastTiles, (unsigned) s->culledSprites,
            (unsigned) s->fastRects, (unsigned) s->fastParts, (unsigned) s->fastBatches,
            (unsigned) s->fastBatchQuads, (unsigned) s->fastFlushes,
            (unsigned) s->fallSmart, (unsigned) s->fallFine, (unsigned) s->fallSym,
            (unsigned) s->fallTile, (unsigned) s->fallState,
            (unsigned) s->ruleHits, (unsigned) s->ruleMisses, (unsigned) s->ruleRebuilds,
            (unsigned) s->customCmds, (unsigned) s->repeatCopies, (unsigned) s->coverFills);
    logInfo("neonx: rule cache topo=%u pl=%u fsp=%u\n", (unsigned) s->topoRebuilds, (unsigned) s->placeHits, (unsigned) s->fadeSplit); nxReportSyncs(s, room, group);
    // (main's ordered sprite-fill flushes: here a sprite's fill refused, NX_WHY_FILL in the sprite slot)
    uint32_t spriteFills = s->syncSlot[NX_WHY_FILL - NX_WHY_CAMHOOK][NX_SLOT_S];
    if (spriteFills != 0)
        logInfo("neonx: room %d group %d ordered sprite-fill flushes %u\n", (int) room, (int) group, (unsigned) spriteFills);
#ifndef CTRPORT_M0B_T1 // lab and -pt forms: the release counts no stats (no NX_STAT_LOG), so no T1 code here
    if ((s->fineFast | s->fineWhy[NX_FINE_GROUP] | s->fineWhy[NX_FINE_SHAPE] | s->fineWhy[NX_FINE_TILES] | s->fineWhy[NX_FINE_OTHER] |
         s->fineWhy[NX_FINE_OP] | s->fineWhy[NX_FINE_ROOM] | s->fineWhy[NX_FINE_COPY]) != 0)
        logInfo("neonx: room %d group %d fine(fast=%u black=%u stock: grp=%u shape=%u tiles=%u oth=%u op=%u room=%u copy=%u "
                "notclean=%u)\n", (int) room, (int) group, (unsigned) s->fineFast, (unsigned) s->fineBlack,
                (unsigned) s->fineWhy[NX_FINE_GROUP], (unsigned) s->fineWhy[NX_FINE_SHAPE], (unsigned) s->fineWhy[NX_FINE_TILES],
                (unsigned) s->fineWhy[NX_FINE_OTHER], (unsigned) s->fineWhy[NX_FINE_OP], (unsigned) s->fineWhy[NX_FINE_ROOM],
                (unsigned) s->fineWhy[NX_FINE_COPY], (unsigned) s->fallFine);
    if ((nxAsrStats.multiSpr | nxAsrStats.multiBat | nxAsrStats.lineRecHit | nxAsrStats.lineFastHit | nxAsrStats.fineHotSpr |
         nxAsrStats.fineHotBat | nxAsrStats.fineHotPart | nxAsrStats.fineHotThin | nxAsrStats.fineTxtHit | nxAsrStats.txtRefSmall |
         nxAsrStats.txtRefSprFont | nxAsrStats.txtRefOther | nxAsrStats.fineInlineHit | nxAsrStats.fineInlineScaled |
         nxAsrStats.fineInlineRot | nxAsrStats.picaBindSync | nxAsrStats.r8TermHit | nxAsrStats.r8BindClip |
         nxAsrStats.r9BlkFast | nxAsrStats.r9MultiHit | nxAsrStats.r9MultiFill) != 0u) {
        logInfo("neonx-asriel: room %d group %d on=%u multi(spr=%u avg=%u bat=%u q=%u) ln(rec=%u rep=%u) "
                "r3(fh=%u/%uq fb=%u fp=%u ftr=%u ft=%u/%ug tref=%u/%u/%u) r8(fi=%u/%u/%u pb=%u th=%u bc=%u) "
                "r9(bf=%u mh=%u fill=%u)\n",
                (int) room, (int) group, (unsigned) (NH_ASR_ALL & ~CtrAsr_spikeOff),
                (unsigned) nxAsrStats.multiSpr, (unsigned) nxAsrStats.multiAvg, (unsigned) nxAsrStats.multiBat, (unsigned) nxAsrStats.multiQuads,
                (unsigned) nxAsrStats.lineRecHit, (unsigned) nxAsrStats.lineFastHit,
                (unsigned) nxAsrStats.fineHotSpr, (unsigned) nxAsrStats.fineHot1Q, (unsigned) nxAsrStats.fineHotBat,
                (unsigned) nxAsrStats.fineHotPart, (unsigned) nxAsrStats.fineHotThin,
                (unsigned) nxAsrStats.fineTxtHit, (unsigned) nxAsrStats.fineTxtGlyphs,
                (unsigned) nxAsrStats.txtRefSmall, (unsigned) nxAsrStats.txtRefSprFont, (unsigned) nxAsrStats.txtRefOther,
                (unsigned) nxAsrStats.fineInlineHit, (unsigned) nxAsrStats.fineInlineScaled, (unsigned) nxAsrStats.fineInlineRot,
                (unsigned) nxAsrStats.picaBindSync, (unsigned) nxAsrStats.r8TermHit, (unsigned) nxAsrStats.r8BindClip,
                (unsigned) nxAsrStats.r9BlkFast, (unsigned) nxAsrStats.r9MultiHit, (unsigned) nxAsrStats.r9MultiFill);
        memset(&nxAsrStats, 0, sizeof(nxAsrStats));
    }
    if ((nxTextStats.joined | nxTextStats.spaces | nxTextStats.corners) != 0u) {
        logInfo("neonx-text: room %d group %d glyphs joined=%u spaces=%u corners=%u\n", (int) room, (int) group,
                (unsigned) nxTextStats.joined, (unsigned) nxTextStats.spaces, (unsigned) nxTextStats.corners);
        memset(&nxTextStats, 0, sizeof(nxTextStats));
    }
    if (nx->entryStats.framesOpp != 0u) {
        uint64_t fallRoom = nx->entryStats.tileFallRoom, fallAdmit = nx->entryStats.tileFallAdmit;
        uint64_t fallScope = nx->entryStats.tileFallScope, fallRule = nx->entryStats.tileFallRule;
        logInfo("neonx-entry: room %d group %d on=%u frames=%llu/%llu cull(opp=%llu drop=%llu keep=%llu ref=%llu why=%u) tile(opp=%llu runs=%llu tiles=%llu fall=%llu: room=%llu admit=%llu scope=%llu rule=%llu; expected)\n",
                (int) room, (int) group, (unsigned) (nxEntryOff == 0u),
                (unsigned long long) nx->entryStats.framesOn, (unsigned long long) nx->entryStats.framesOpp,
                (unsigned long long) nx->entryStats.cullOpp, (unsigned long long) nx->entryStats.cullDrop,
                (unsigned long long) nx->entryStats.cullKeep, (unsigned long long) nx->entryStats.cullRefuse,
                (unsigned) nx->entryStats.cullRefWhy,
                (unsigned long long) nx->entryStats.tileOpp, (unsigned long long) nx->entryStats.tileRuns,
                (unsigned long long) nx->entryStats.tileTiles, (unsigned long long) (fallRoom + fallAdmit + fallScope + fallRule),
                (unsigned long long) fallRoom, (unsigned long long) fallAdmit, (unsigned long long) fallScope,
                (unsigned long long) fallRule);
    }
#ifdef M0B_TC_ID
    // (owned: frames the cameras' own entries drew, unrecorded; direct and repeat: part draws the identity part entry
    // answered itself, by its direct answer and by a run's repeat, m0bTcIdDirect and m0bTcIdFold)
    if (nx->entryStats.idAsked != 0u)
        logInfo("neonx-identity: room %d group %d asked=%llu owned=%llu refused=%llu parts(direct=%u repeat=%u)\n",
                (int) room, (int) group, (unsigned long long) nx->entryStats.idAsked, (unsigned long long) nx->entryStats.idTaken,
                (unsigned long long) (nx->entryStats.idAsked - nx->entryStats.idTaken), (unsigned) m0bTc->idDirects,
                (unsigned) m0bTc->idRepeats);
    m0bTc->idDirects = m0bTc->idRepeats = 0;
#ifdef CTRPORT_QUICK_REPEAT
    // (ctr_quick.h's classes: the producer's, the tail's and its seat's takes and cells, then each decline, EXPECTED
    // ones changing nothing drawn; the tail's cells are within the repeat count above)
    {
        const uint32_t* q = CtrQuick_counts;
        uint32_t qAny = 0, qOdd = 0;
        for (uint32_t i = 0; CTR_QUICK_COUNTS > i; i++) qAny |= q[i];
        for (uint32_t i = CTR_QUICK_UNEXPECTED; CTR_QUICK_COUNTS > i; i++) qOdd |= q[i];
        if (qAny != 0u)
            logInfo("neonx-quick: %sroom %d group %d take=%u tail(take=%u cells=%u) seat(take=%u cells=%u) "
                    "expected(clip=%u shut=%u norun=%u loan=%u alpha=%u l6b=%u seat=%u) "
                    "unexpected(state=%u operand=%u scope=%u sprite=%u range=%u live=%u entry=%u tlive=%u)\n",
                    qOdd != 0u ? "UNEXPECTED " : "", (int) room, (int) group, (unsigned) q[CTR_QUICK_NUM_TAKE],
                    (unsigned) q[CTR_QUICK_TAIL_TAKE], (unsigned) q[CTR_QUICK_TAIL_CELLS], (unsigned) q[CTR_QUICK_SEAT_TAKE],
                    (unsigned) q[CTR_QUICK_SEAT_CELLS], (unsigned) q[CTR_QUICK_NUM_CLIP], (unsigned) q[CTR_QUICK_NUM_SHUT],
                    (unsigned) q[CTR_QUICK_TAIL_NORUN], (unsigned) q[CTR_QUICK_TAIL_LOAN], (unsigned) q[CTR_QUICK_TAIL_ALPHA],
                    (unsigned) q[CTR_QUICK_TAIL_L6B], (unsigned) q[CTR_QUICK_SEAT_NO], (unsigned) q[CTR_QUICK_NUM_STATE],
                    (unsigned) q[CTR_QUICK_NUM_OPERAND], (unsigned) q[CTR_QUICK_NUM_SCOPE], (unsigned) q[CTR_QUICK_NUM_SPRITE],
                    (unsigned) q[CTR_QUICK_NUM_RANGE], (unsigned) q[CTR_QUICK_NUM_LIVE], (unsigned) q[CTR_QUICK_TAIL_ENTRY],
                    (unsigned) q[CTR_QUICK_TAIL_LIVE]);
        memset(CtrQuick_counts, 0, sizeof CtrQuick_counts);
    }
#endif
#endif
    memset(&nx->entryStats, 0, sizeof(nx->entryStats));
    if ((nx->rbFrames | nx->rbReads | nx->rbSlice2Ok | nx->rbSlice2Refused | nx->rbFaults) != 0u) {
        logInfo("neonx-readback: room %d group %d mode=%u frames=%u rdr=%u reads=%u s2(ok=%u ref=%u) dual=%u str=%u(rows=%u utk=%u) fault=%u\n",
                (int) room, (int) group, (unsigned) nxReadbackMode, (unsigned) nx->rbFrames, (unsigned) nx->rbReaderFrames,
                (unsigned) nx->rbReads, (unsigned) nx->rbSlice2Ok, (unsigned) nx->rbSlice2Refused,
                (unsigned) nx->rbSyncDual, (unsigned) nx->rbStrips, (unsigned) nx->rbStripRows,
                (unsigned) nx->rbUtkCalls, (unsigned) nx->rbFaults);
        nx->rbFrames = nx->rbReaderFrames = nx->rbReads = nx->rbSlice2Ok = nx->rbSlice2Refused = 0u;
        nx->rbSyncDual = nx->rbStrips = nx->rbStripRows = nx->rbUtkCalls = nx->rbFaults = 0u;
    }
    if ((nxSrStats.moved | nxSrStats.armed | nxSrStats.culled | nxSrStats.refused) != 0u) {
        logInfo("neonx-sr: room %d group %d mode=%u text glyphs: moved=%u armed=%u culled-synced=%u refused=%u\n",
                (int) room, (int) group, (unsigned) nxSrMode, (unsigned) nxSrStats.moved, (unsigned) nxSrStats.armed,
                (unsigned) nxSrStats.culled, (unsigned) nxSrStats.refused);
        memset(&nxSrStats, 0, sizeof(nxSrStats));
    }
#endif
    if (nx->prof != nullptr) nhProfReport(nx->prof, room, group);
    memset(&nx->stats, 0, sizeof(nx->stats));
}

static NX_M0B_COLD __attribute__((unused)) bool nxIsDeferring(void) {
    NxState* nx = nxState;
    return nx != nullptr && nx->active && nx->inView && nx->onApp && !nx->inFlush;
}

// Defer a lingering copy only under the same terminal and camera contracts as an ordinary sprite.
// With this bit off, its stock brackets still need the recorded work to drain before they draw.
static NX_M0B_COLD __attribute__((unused)) bool nxTryDeferLinger(Renderer* renderer, M0b* m, const M0bDraw* d, int32_t tpag,
                                         float x, float y, float ox, float oy, const ComposeLingerCopy* c) {
    uint32_t detail = 0;
    NxState* nx = nxState;
    if (nx == nullptr || !nx->active || !nx->inView || !nx->onApp || nx->inFlush) return false;
    uint32_t cnt = d->res.count;
    if ((CtrNeonX_mask & NH_DEFER_LINGER) == 0u || !nx->curState.plainWorld ||
        d->refuse != 0 || d->extend != 0 || m0bFakeGroup != 0 || m0bInkCheck != 0 || cnt > COMPOSE_MAX_PIECES) {
        nxSync(nx, NX_WHY_ROUTE, 0);
        return false;
    }
    nx->admSlot = NX_SLOT_S;
    float alpha = c->alpha;
    uint8_t spriteFlags = 0u; // (NX_SPRITE_KEEP_BOXEDGE: an atlas button's copy syncs, as it did)
    uint32_t why = nxAdmitS(nx, renderer, nullptr, tpag, tpag, ox, oy, c->xscale, c->yscale, c->angle, &alpha, &detail,
                            &spriteFlags, false);
    if (why == NX_ADMIT && (spriteFlags & NX_SPRITE_ART) != 0u) why = NX_WHY_HOOK, detail = 1;
    if (why != NX_ADMIT || detail != NX_TERM_OK) {
        nxSync(nx, why == NX_ADMIT ? NX_WHY_OWNER : why, detail);
        return false;
    }
    const ComposeFrame* f = &m->frame;
    uint32_t emitN = 0u;
    for (uint32_t k = 0; k < cnt; k++) {
        const ComposePiece* p = &d->res.pieces[k];
        if (p->op != COMPOSE_OP_TRANSLATE || p->panel >= COMPOSE_PANELS ||
            (p->flags & (COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_GATED)) != 0 ||
            !(p->dx >= -32768.0f && p->dx <= 32767.0f && p->dy >= -32768.0f && p->dy <= 32767.0f) ||
            (p->panel == COMPOSE_PANEL_TOP && (p->clipRect.x0 < 40 || p->clipRect.x1 > 360))) {
            nxSync(nx, NX_WHY_ROUTE, 0);
            return false;
        }
        if (p->alpha != 0u && p->clipRect.x0 < p->clipRect.x1 && p->clipRect.y0 < p->clipRect.y1) emitN++;
    }
    if (emitN == 0u) {
        CtrNeonX_clearUtkRun();
        return true;
    }
    nhEnsureNotGroup(nx, m);
    if (nx->cmdN + emitN > NX_MAX_CMDS || nx->customSetN + emitN > NX_MAX_CUSTOM_SET ||
        nx->extraCamN + emitN > NX_MAX_EXTRA_CAMS) {
        nxFlushNow(nx, false, 0);
    }
    for (uint32_t k = 0; k < cnt; k++) {
        const ComposePiece* p = &d->res.pieces[k];
        if (p->alpha == 0u || p->clipRect.x0 >= p->clipRect.x1 || p->clipRect.y0 >= p->clipRect.y1) continue;
        float idxf = floorf(p->dx), idyf = floorf(p->dy);
        TwoCamCamera cam;
        cam.on = 1u;
        cam.panel = p->panel == COMPOSE_PANEL_BOTTOM ? TWOCAM_PANEL_BOTTOM : TWOCAM_PANEL_TOP;
        cam.dx = (int16_t) idxf;
        cam.dy = (int16_t) idyf;
        cam.clip[0] = p->clipRect.x0; cam.clip[1] = p->clipRect.y0;
        cam.clip[2] = p->clipRect.x1; cam.clip[3] = p->clipRect.y1;
        uint8_t tg = nxAddCustomSet(nx, &cam, 1u);
        uint32_t ci = nx->cmdN++;
        NxCmd* cmd = &nx->cmds[ci];
        cmd->op = NX_OP_SPRITE;
        nxPushMask(cmd, tg);
        cmd->flags = (uint8_t) ((c->angle != 0.0f) ? NX_SPRITE_ROTATED : spriteFlags);
        cmd->tpag = tpag;
        cmd->color = c->blend;
        cmd->a = x + (p->dx - idxf) * f->cx;
        cmd->b = y + (p->dy - idyf) * f->cy;
        cmd->c = ox;
        cmd->d = oy;
        cmd->e = c->xscale;
        cmd->f = c->yscale;
        cmd->g = c->angle;
        cmd->h = m0bSpritePieceAlpha(c->alpha, p->alpha);
        nxBucketPush(nx, ci, cmd->op, cmd->mask, cmd->customIdx);
        if (nx->logicalArmed != 0u) nxMarkLogicalSkip(nx, ci);
    }
    CtrNeonX_clearUtkRun();
    return true;
}

static NX_M0B_COLD bool nxIniSet(int p) {
    if (p < 0 || (uint32_t) p > NX_MASK_MAX) return false;
    CtrNeonX_mask = (uint32_t) p;
    if ((CtrNeonX_mask & NX_INKFREE) != 0) TwoCam_labOn |= TWOCAM_LAB_INKFREE;
    else TwoCam_labOn &= ~TWOCAM_LAB_INKFREE;
    logInfo("neonx: compose_neonx = %d (obs=%u inkfree=%u persist=%u zero=%u defer=%u fast=%u fsmart=%u stat=%u | str2=%u rule2=%u pica=%u bkt=%u fade=%u txtln=%u fsmA=%u prof=%u l1d=%u | picaAll=%u rule3=%u dRoute=%u dGrp=%u dLng=%u strV2=%u noKick=%u repV4=%u | bat2=%u tp2=%u r3b=%u tsnp=%u ssnp=%u excF=%u)\n",
            p, (unsigned) (p & 1), (unsigned) ((p >> 1) & 1), (unsigned) ((p >> 2) & 1),
            (unsigned) ((p >> 3) & 1), (unsigned) ((p >> 4) & 1), (unsigned) ((p >> 5) & 1),
            (unsigned) ((p >> 6) & 1), (unsigned) ((p >> 7) & 1),
            (unsigned) ((p >> 8) & 1), (unsigned) ((p >> 9) & 1), (unsigned) ((p >> 10) & 1),
            (unsigned) ((p >> 11) & 1), (unsigned) ((p >> 12) & 1), (unsigned) ((p >> 13) & 1),
            (unsigned) ((p >> 14) & 1), (unsigned) ((p >> 15) & 1), (unsigned) ((p >> 16) & 1),
            (unsigned) ((p >> 17) & 1), (unsigned) ((p >> 18) & 1), (unsigned) ((p >> 19) & 1),
            (unsigned) ((p >> 20) & 1), (unsigned) ((p >> 21) & 1), (unsigned) ((p >> 22) & 1),
            (unsigned) ((p >> 23) & 1), (unsigned) ((p >> 24) & 1),
            (unsigned) ((p >> 25) & 1), (unsigned) ((p >> 26) & 1), (unsigned) ((p >> 27) & 1),
            (unsigned) ((p >> 28) & 1), (unsigned) ((p >> 29) & 1), (unsigned) ((p >> 30) & 1));
    return true;
}

#ifndef CTRPORT_M0B_T1 // compose_asriel_spike's reader and the Original batch's report: test builds only
// compose_asriel_spike = N: the Asriel port's parts in N (NH_ASR_*, ctr_neonx.h) stay on and the others
// go off; 0 is the stock paths, the rollback arm in the same package. The key absent is NH_ASR_ALL, as a release ships.
// A value with a bit outside NH_ASR_ALL is refused: UNEXPECTED here, and the setting stays as it was.
static NX_M0B_COLD bool nxAsrIniSet(int p) {
    if (p < 0 || ((uint32_t) p & ~(uint32_t) NH_ASR_ALL) != 0u) {
        logInfo("neonx: UNEXPECTED compose_asriel_spike = %d has bits outside %u: refused (it stays %u)\n", p,
                (unsigned) NH_ASR_ALL, (unsigned) (NH_ASR_ALL & ~CtrAsr_spikeOff));
        return false;
    }
    CtrAsr_spikeOff = NH_ASR_ALL & ~(uint32_t) p;
    logInfo("neonx: compose_asriel_spike = %d (splitMulti=%u origBatch=%u fineBlacken=%u fastLine=%u fineHot=%u fineText=%u "
            "fineInl=%u recFast=%u picaBind=%u fineBlkMulti=%u react=%u)\n", p,
            (unsigned) (p & 1), (unsigned) ((p >> 1) & 1), (unsigned) ((p >> 2) & 1), (unsigned) ((p >> 3) & 1),
            (unsigned) ((p >> 8) & 1), (unsigned) ((p >> 9) & 1), (unsigned) ((p >> 10) & 1), (unsigned) ((p >> 11) & 1),
            (unsigned) ((p >> 12) & 1), (unsigned) ((p >> 15) & 1), (unsigned) ((p >> 4) & 1));
    return true;
}
static NX_M0B_COLD void nxAsrOrigReport(void) {
    if (CtrAsr_origStats[0] != 0u || CtrAsr_origStats[1] != 0u || CtrAsr_origStats[4] != 0u) {
        logInfo("neonx-asriel-orig: on=%u bat=%u spr=%u avg=%u turn=%u ref=%u\n",
                (unsigned) (NH_ASR_ALL & ~CtrAsr_spikeOff),
                (unsigned) CtrAsr_origStats[0], (unsigned) CtrAsr_origStats[1],
                (unsigned) CtrAsr_origStats[2], (unsigned) CtrAsr_origStats[3], (unsigned) CtrAsr_origStats[4]);
        memset(CtrAsr_origStats, 0, sizeof(CtrAsr_origStats));
    }
}
static NX_M0B_COLD bool nxReadbackIniSet(int p) {
    if (p < 0 || p > 2) {
        logInfo("neonx: UNEXPECTED compose_neonx_readback = %d is not 0..2: refused (it stays %u)\n", p, (unsigned) nxReadbackMode);
        return false;
    }
    nxReadbackMode = (uint8_t) p;
    logInfo("neonx: compose_neonx_readback = %d (forkA=%u forcedFault=%u)\n", p, (unsigned) (p != 0), (unsigned) (p == 2));
    return true;
}
static NX_M0B_COLD bool nxSrIniSet(int p) {
    if (p < 0 || p > 2) {
        logInfo("neonx: UNEXPECTED compose_screenread = %d is not 0..2: refused (it stays %u)\n", p, (unsigned) nxSrMode);
        return false;
    }
    nxSrMode = (uint8_t) p;
    logInfo("neonx: compose_screenread = %d (text=%u refuseControl=%u)\n", p, (unsigned) (p == 1), (unsigned) (p == 2));
    return true;
}
#endif
// (release form too: the same selection as the route's admission, so the handback steps aside only where readback reads)
static NX_M0B_COLD bool nxReadbackSkipHeatHandback(void) {
    return nxReadbackMode != NX_RB_OFF && m0bTcOn != 0 &&
           (CtrNeonX_mask & (NX_OBS_UNBLOCK | NX_DEFER_2PASS)) == (NX_OBS_UNBLOCK | NX_DEFER_2PASS);
}
#ifndef CTRPORT_M0B_T1
static NX_M0B_COLD void nxSayRbRefuse(NxState* nx, const M0b* m, uint32_t why) {
    if (nx->rbSaidRefuse != 0u) return;
    nx->rbSaidRefuse = 1u;
    logInfo("neonx: UNEXPECTED room %d group %d: Slice-2 logical target unavailable before draw 0 (why=%u; game frame %d)\n",
            m != nullptr ? (int) m->battle.room : -1, m != nullptr ? (int) m->battle.group : -1,
            (unsigned) why, (int) m0bGameFrame());
}
static NX_M0B_COLD void nxSayRbFault(NxState* nx, const M0b* m, uint32_t why) {
    if (nx->rbSaidFault != 0u) return;
    nx->rbSaidFault = 1u;
    logInfo("neonx: UNEXPECTED room %d group %d: logical readback failed closed (why=%u; game frame %d; M0B_HEAT_SOURCE_REFUSED)\n",
            m != nullptr ? (int) m->battle.room : -1, m != nullptr ? (int) m->battle.group : -1,
            (unsigned) why, (int) m0bGameFrame());
}
#else
static NX_M0B_COLD void nxSayRbRefuse(NxState* nx, const M0b* m, uint32_t why) { (void) nx; (void) m; (void) why; }
static NX_M0B_COLD void nxSayRbFault(NxState* nx, const M0b* m, uint32_t why) { (void) nx; (void) m; (void) why; }
#endif
// compose_neonx_entry (the lab and -pt forms alone; a release reads no key and ships nxEntryOff's 0, the entry on): 0
// the entry off, 1 on. Any other value is refused (UNEXPECTED here) and the entry stays as it was.
static NX_M0B_COLD bool nxEntrySet(int p) {
    if (p != 0 && p != 1) {
#ifndef CTRPORT_M0B_T1
        logInfo("neonx: UNEXPECTED compose_neonx_entry = %d is not 0 or 1: refused (it stays %u)\n", p,
                (unsigned) (nxEntryOff == 0u));
#endif
        return false;
    }
    nxEntryOff = p == 0 ? 1u : 0u;
#ifndef CTRPORT_M0B_T1
    logInfo("neonx: compose_neonx_entry = %d\n", p);
#endif
    return true;
}

// The admission's reasons (nxSync's NX_WHY_* classes), each said once a battle (nxSaySync): UNEXPECTED for an entry
// under the cameras that is neither a known hook nor the renderer's own.
static const char nxWhyNames[NX_WHY_COUNT][10] = { "capacity", "route", "extend", "fade", "excursion", "surface", "primitive",
                                                   "tiled", "camhook", "hook", "owner", "fill", "repeat", "unknown", "term", "strips" };
static NX_M0B_COLD void nxSaySync(NxState* nx, uint32_t why, uint32_t detail) {
    nx->said |= 1u << why;
    const M0b* m = m0bState;
    logInfo("neonx: room %d group %d: %sa draw goes the cameras' own way (%s, detail %u, entry %#x; said once a battle; game frame %d)\n",
            m != nullptr ? (int) m->battle.room : -1, m != nullptr ? (int) m->battle.group : -1,
            why == NX_WHY_UNKNOWN ? "UNEXPECTED " : "", nxWhyNames[why], (unsigned) detail, why == NX_WHY_UNKNOWN ? (unsigned) (uintptr_t) nx->unkEntry : 0u, (int) m0bGameFrame());
}

// A frame nxBeginFrame leaves to the cameras' stock path (NX_DECLINE_*), said once a battle each.
static NX_M0B_COLD void nxSayDecline(NxState* nx, const M0b* m, uint32_t why) {
    nx->said |= 1u << (16u + why);
    logInfo("neonx: room %d group %d: frame on the cameras' stock path (%s; said once a battle; game frame %d)\n",
            (int) m->battle.room, (int) m->battle.group, why == NX_DECLINE_RETAIN ? "a retained row" : "game over's room",
            (int) m0bGameFrame());
}

// The admission's per-draw syncs (NX_WHY_CAMHOOK..STRIPS; a stock frame and a drain are counted apart: dec, rel, term,
// cap) by detail and by slot, one line a class that synced: the detail is the camera hook (1 the swipe's claim, 2 an
// unknown entry), the hook (1 smalltext sprite, 2 boxedge, 3 pixgrid, 4 bubble writer), the owner (NX_TERM_*) or an unknown entry's slot; the
// slots are S, P, PC, POS, other (rectangle, line, primitive, text) and the strip run.
static NX_M0B_COLD void nxReportSyncs(const NxStats* s, int16_t room, int16_t group) {
    for (uint32_t w = 0; NX_WHY_COUNT - NX_WHY_CAMHOOK > w; w++) {
        if (s->syncWhy[NX_WHY_CAMHOOK + w] == 0) continue;
        const uint32_t* d = s->syncDetail[w];
        const uint32_t* k = s->syncSlot[w];
        logInfo("neonx: room %d group %d syncs %s=%u drained=%u detail=%u,%u,%u,%u,%u,%u,%u,%u slot=%u,%u,%u,%u,%u,%u\n",
                (int) room, (int) group, nxWhyNames[NX_WHY_CAMHOOK + w], (unsigned) s->syncWhy[NX_WHY_CAMHOOK + w],
                (unsigned) s->syncDrained[w], (unsigned) d[0], (unsigned) d[1], (unsigned) d[2], (unsigned) d[3],
                (unsigned) d[4], (unsigned) d[5], (unsigned) d[6], (unsigned) d[7], (unsigned) k[0], (unsigned) k[1],
                (unsigned) k[2], (unsigned) k[3], (unsigned) k[4], (unsigned) k[5]);
    }
    // Smalltext's text calls laid out at their Draw and recorded as glyphs (nhGlyphText), none of them a drain. Lab
    // only: the release form has no line for it.
#ifndef CTRPORT_M0B_T1
    if (s->glyphTexts != 0)
        logInfo("neonx: room %d group %d smalltext glyph texts=%u lost=%u\n", (int) room, (int) group, (unsigned) s->glyphTexts,
                (unsigned) s->glyphLost);
    if ((nxSharpStats.draws | nxSharpStats.declined) != 0u) {
        logInfo("neonx-magic: room %d group %d scoped draws=%u runs=%u sets=%u declined=%u\n", (int) room,
                (int) group, (unsigned) nxSharpStats.draws, (unsigned) (nxSharpStats.closes - nxSharpStats.joined),
                (unsigned) (nxSharpStats.sets - nxSharpStats.empty), (unsigned) nxSharpStats.declined);
        memset(&nxSharpStats, 0, sizeof(nxSharpStats));
    }
    if (nxMagicAsked.asked != 0u) {
        logInfo("neonx-magic: room %d group %d kept answers asked again=%u wrong=%u\n", (int) room, (int) group,
                (unsigned) nxMagicAsked.asked, (unsigned) nxMagicAsked.wrong);
        memset(&nxMagicAsked, 0, sizeof(nxMagicAsked));
    }
#endif
}

// ===[ Split waving-rows surface-sprite batcher (G91's melt, G47; Neon-H R19) ]=== (the echo's fsmA is bit 14)
// Mask bit NH_UTK_WAVER (on in NX_DEFAULT_MASK; compose_neonx without bit 14 = the per-row path). Batches the
// waving-rows builtin's dynamic surface-sprite rows (z_utkill_waver.c) under ONE backend-2 drawpath bracket + ONE
// Compose_resolve/commit when uniform (or exact per-row resolve otherwise). Its own refusals come before the bracket
// opens (each row then drawn through Renderer_drawSpritePartExt as before). An unlisted multi-piece bracket emits
// and commits only its head: a later piece may refuse, but a piece already drawn cannot be rolled back.

static NxWaverRow nhUtkwRows[640] __attribute__((section(".bss.neonx")));
// Direct strip calls refused (nxUtkDirect), by reason. A refused call's rows go to the part entry one by one, which
// records (or syncs) and counts them itself; reported with utkw.
enum { NX_UTKD_ADMIT, NX_UTKD_ROOM, NX_UTKD_RULE, NX_UTKD_CAPTURE, NX_UTKD_REASONS };
static uint32_t nhUtkdFall[NX_UTKD_REASONS] __attribute__((section(".bss.neonx")));

// The direct path's recorder: a Fork A reader frame with a capture, the cameras' own part entry in front, in the view
// on the application surface, no group run and no drain open. The Heat producer collects its rows only under it.
NX_M0B_INL bool nxUtkDirectLive(const NxState* nx, const Renderer* renderer) {
    return nx != nullptr && nx->active != 0u && nx->rbFrame != 0u && nx->capturedN != 0u && renderer != nullptr &&
           renderer->vtable != nullptr && renderer->vtable->drawSpritePart == NX_RB_PICK(nx, nxDrawSpritePart) &&
           nx->inView != 0u && nx->onApp != 0u && nx->inFlush == 0u && nx->grpOpen == 0u &&
           renderer->dataWin != nullptr && renderer->runner != nullptr;
}

// Fork A direct path (under nxUtkDirectLive): a captured sprite's rows as ONE NX_OP_STRIPS (NX_STRIPS_SURFACE), what
// the part entry's strip coalescer (nxDrawSpritePartT) records for the same rows one at a time: the same clip, rows,
// mask, colour and alpha, sequence and placement credit. Returns n (every row taken, or none left to draw after the
// clip) or 0 (refused, counted, before anything is recorded or credited: the caller draws every row).
static NX_M0B_COLD __attribute__((unused)) int32_t nxUtkDirect(NxState* nx, Renderer* renderer, int32_t tpagIndex,
                                                               float left, float width, uint32_t colour, float alpha,
                                                               int32_t n, const float* tops, const float* xs,
                                                               const float* ys) {
    DataWin* ndw = renderer->dataWin;
    const NxCapturedSprite* cap = nxFindCapturedByTpag(nx, tpagIndex);
    if (cap == nullptr || (uint32_t) tpagIndex >= ndw->tpag.count) {
        nhUtkdFall[NX_UTKD_CAPTURE]++;
        return 0;
    }
    const TexturePageItem* tp = &ndw->tpag.items[tpagIndex];
    uint32_t count = 0u;
    float loX = 1.0e30f, loY = 1.0e30f, hiX = -1.0e30f, hiY = -1.0e30f, loB = 1.0e30f;
    for (int32_t k = 0; k < n; k++) {
        float l = left, t = tops[k], w = width, h = 1.0f, x = xs[k], y = ys[k];
        if (tp->targetX > l) { float off = tp->targetX - l; x += off; w -= off; l = 0.0f; } else l -= tp->targetX;
        if (tp->targetY > t) { float off = tp->targetY - t; y += off; h -= off; t = 0.0f; } else t -= tp->targetY;
        if (w > tp->sourceWidth - l) w = tp->sourceWidth - l;
        if (h > tp->sourceHeight - t) h = tp->sourceHeight - t;
        if (w <= 0.0f || h <= 0.0f) continue;
        nhUtkwRows[count].sx = l; nhUtkwRows[count].sy = t;
        nhUtkwRows[count].sw = w; nhUtkwRows[count].sh = h;
        nhUtkwRows[count].x = x;  nhUtkwRows[count].y = y;
        if (x < loX) loX = x;
        if (y < loY) loY = y;
        if (x + w > hiX) hiX = x + w;
        if (y + h > hiY) hiY = y + h;
        if (y + h < loB) loB = y + h;
        count++;
    }
    if (count == 0u) return n;
    uint32_t detail = 0u;
    M0bTc* tc = m0bTc; M0b* m0 = m0bState;
    if (tc == nullptr || m0 == nullptr ||
        nxAdmitSlot(nx, renderer, NX_SLOT_P, nxOwner(renderer), tpagIndex, &detail, false) != NX_ADMIT) {
        nhUtkdFall[NX_UTKD_ADMIT]++;
        return 0;
    }
    if (!nxRoomFor(nx, 1u + NX_RB_RESERVE(true, nx), count * 8u, 0u)) {
        nhUtkdFall[NX_UTKD_ROOM]++;
        return 0;
    }
    // The rule lookups below credit their placement once (nxMarkSeen), for the first row; the part entry credits each
    // row, and TwoCam_seenHook makes the credits the next frame's camera weights. Scaled to count when taken, undone
    // when refused (the rows' own asks then credit them).
    uint16_t seen0[COMPOSE_MAX_PLACEMENTS];
    memcpy(seen0, tc->seenAdd, sizeof seen0);
    uint8_t tag = 0xFDu;
    float am = 1.0f;
    // The rules read the rows' union box. A stay guard taken on the union holds for every row (a row inside a box that
    // covers no view edge covers none either), but a margin guard reads the box's bottom: it holds for every row only
    // when the highest row's bottom passes it. Rows straddling the margin go one by one, each its own answer.
    const bool marginAll = nhStayMarginOk(&m0->frame, false, true, loX, loY, hiX, loB, true, true);
    if (tc->pair.drawHookOn == 0) {
        tag = nx->allMask;
    } else {
        const VMContext* vm = renderer->runner->vmContext;
        const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
        uint16_t obj = 0u;
        if (inst != nullptr && !nxExcOwned(m0, inst) && vm->currentEventType == EVENT_DRAW &&
            vm->currentEventSubtype != 64 && vm->currentEventSubtype != 74 && vm->currentEventSubtype != 75 &&
            m0bTcFastObj(m0, vm, inst, &obj) && obj < NX_MAX_OBJS) {
            uint8_t wantPlace = COMPOSE_MAX_PLACEMENTS;
            uint32_t rgen = nxActiveRuleGen(nx);
            if ((CtrNeonX_mask & NX_OBJ_PERSIST) != 0 && nx->objGen[obj] == rgen) {
                const NxObjRule* rule = &nx->objRule[obj];
                if (rule->kind == NX_OR_PLACE && rule->place0 < COMPOSE_MAX_PLACEMENTS &&
                    ((rule->flags & 2u) == 0u || marginAll) &&
                    nhStayMarginOk(&m0->frame, (rule->flags & 1u) != 0u, (rule->flags & 2u) != 0u,
                                   loX, loY, hiX, hiY, true, true)) {
                    wantPlace = rule->place0;
                } else if (rule->kind == NX_OR_FIXED && rule->mask0 < 0xFBu) {
                    tag = rule->mask0;
                    nxMarkSeen(tc, rule->place0, 1u);
                } else if (rule->kind == NX_OR_RES_ROW &&
                           rule->v3.subKind == COMPOSE_SPEC_RULE_INSTANCE_ROW &&
                           ((rule->flags & 2u) == 0u || marginAll)) {
                    uint8_t pt = nhEvalV3Rule(nx, tc, m0, inst, COMPOSE_CALL_SPRITE, rule->place0,
                                              rule->place1, rule->flags, &rule->v3,
                                              loX, loY, hiX, hiY, true, true, &am, nullptr);
                    if (pt < 0xFBu && !(nx->logicalArmed != 0u && am != 1.0f)) {
                        tag = pt;
                    }
                }
            }
            if (tag >= 0xFBu && wantPlace == COMPOSE_MAX_PLACEMENTS) {
                uint32_t sk = m0bTcFastKey(m0, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, tpagIndex);
                const NxSiteRule* sr = &nx->siteRule[(obj ^ sk ^ (sk >> 11)) & (NX_MAX_SITE_SLOTS - 1u)];
                if (sr->gen == rgen && sr->obj == obj && sr->key == sk) {
                    if (sr->kind == NX_OR_PLACE && sr->place0 < COMPOSE_MAX_PLACEMENTS &&
                        ((sr->flags & 2u) == 0u || marginAll) &&
                        nhStayMarginOk(&m0->frame, (sr->flags & 1u) != 0u, (sr->flags & 2u) != 0u,
                                       loX, loY, hiX, hiY, true, true)) {
                        wantPlace = sr->place0;
                    } else if (sr->kind == NX_OR_RES_ROW &&
                               sr->v3.subKind == COMPOSE_SPEC_RULE_INSTANCE_ROW &&
                               ((sr->flags & 2u) == 0u || marginAll)) {
                        uint8_t pt = nhEvalV3Rule(nx, tc, m0, inst, COMPOSE_CALL_SPRITE, sr->place0,
                                                  sr->place1, sr->flags, &sr->v3,
                                                  loX, loY, hiX, hiY, true, true, &am, nullptr);
                        if (pt < 0xFBu && !(nx->logicalArmed != 0u && am != 1.0f)) {
                            tag = pt;
                        }
                    }
                }
            }
            if (tag >= 0xFBu && wantPlace < COMPOSE_MAX_PLACEMENTS) {
                NxPlaceMap* pm = &nx->placeMap[wantPlace];
                if (pm->placeGen == nx->placeGen && (pm->kind == 1u || pm->kind == 2u) &&
                    !(nx->logicalArmed != 0u && pm->alphaMul != 1.0f)) {
                    uint8_t pt = nhLookupPlace(nx, tc, wantPlace, &am, nullptr);
                    if (pt < 0xFBu) tag = pt;
                }
            }
        }
    }
    if (tag >= 0xFBu) {
        memcpy(tc->seenAdd, seen0, sizeof seen0);
        nhUtkdFall[NX_UTKD_RULE]++;
        return 0;
    }
    uint32_t ao = nx->auxN;
    for (uint32_t i = 0; i < count; i++) {
        float* dst = &nx->aux[ao + i * 8u];
        dst[0] = nhUtkwRows[i].sx; dst[1] = nhUtkwRows[i].sy;
        dst[2] = nhUtkwRows[i].sw; dst[3] = nhUtkwRows[i].sh;
        dst[4] = nhUtkwRows[i].x;  dst[5] = nhUtkwRows[i].y;
        dst[6] = 1.0f;             dst[7] = 1.0f;
    }
    nx->auxN = ao + count * 8u;
    uint32_t ci = nx->cmdN++;
    NxCmd* c = &nx->cmds[ci];
    c->op = NX_OP_STRIPS;
    nxPushMask(c, tag);
    c->flags = NX_STRIPS_SURFACE;
    c->tpag = tpagIndex; c->color = colour;
    c->a = nxI32ToF(cap->surfaceId);
    c->b = nxU32ToF(cap->version);
    c->c = 0.0f; c->d = 0.0f; c->e = 0.0f;
    c->u0 = ao; c->u1 = count; c->h = alpha * am;
    nxBucketPush(nx, ci, c->op, c->mask, c->customIdx);
    tc->seq += count; tc->n.draws += count;
    for (uint32_t p = 0; p < COMPOSE_MAX_PLACEMENTS; p++) {
        uint32_t once = (uint16_t) (tc->seenAdd[p] - seen0[p]);
        if (once != 0u) tc->seenAdd[p] = (uint16_t) (tc->seenAdd[p] + once * (count - 1u));
    }
    nx->rbUtkCalls++;
    nx->rbStrips++;
    nx->rbStripRows += count;
    return n;
}

// The Heat producer (z_utflames_waver.c) holds its rows back only for a sprite the live recorder has captured, so the
// direct path takes them or refuses them (counted) for the producer to draw one by one.
NX_M0B_COLD bool CtrM0b_heatWaverReady(Renderer* renderer, int32_t spriteIndex, int32_t subimg) {
    NxState* nx = nxState;
    if ((CtrNeonX_mask & NH_UTK_WAVER) == 0 || !nxUtkDirectLive(nx, renderer)) return false;
    int32_t tpagIndex = Renderer_resolveTPAGIndex(renderer->dataWin, spriteIndex, subimg);
    return tpagIndex >= 0 && nxFindCapturedByTpag(nx, tpagIndex) != nullptr;
}

#if defined(M0B_FAST_AS)
static struct {
    uint32_t calls;
    uint32_t batched;
    uint32_t rows;
    uint32_t uniformCalls;
    uint32_t fallback;
    uint32_t lastReason;
} nhUtkwStat __attribute__((section(".bss.neonx")));

#ifndef CTRPORT_M0B_T1
static NX_M0B_COLD void nxUtkwReport(int16_t room, int16_t group) {
    if ((nhUtkdFall[NX_UTKD_ADMIT] | nhUtkdFall[NX_UTKD_ROOM] | nhUtkdFall[NX_UTKD_RULE] |
         nhUtkdFall[NX_UTKD_CAPTURE]) != 0u) {
        logInfo("neonx: room %d group %d utk direct refused (admit=%u room=%u rule=%u capture=%u; expected: the rows "
                "go one by one)\n", (int) room, (int) group, (unsigned) nhUtkdFall[NX_UTKD_ADMIT],
                (unsigned) nhUtkdFall[NX_UTKD_ROOM], (unsigned) nhUtkdFall[NX_UTKD_RULE],
                (unsigned) nhUtkdFall[NX_UTKD_CAPTURE]);
        memset(nhUtkdFall, 0, sizeof(nhUtkdFall));
    }
    if (nhUtkwStat.calls == 0) return;
    logInfo("neonx: room %d group %d utkw(on=%u calls=%u batched=%u rows=%u uni=%u fall=%u last=%u)\n",
            (int) room, (int) group, (unsigned) ((CtrNeonX_mask & NH_UTK_WAVER) != 0), (unsigned) nhUtkwStat.calls,
            (unsigned) nhUtkwStat.batched, (unsigned) nhUtkwStat.rows, (unsigned) nhUtkwStat.uniformCalls,
            (unsigned) nhUtkwStat.fallback, (unsigned) nhUtkwStat.lastReason);
    memset(&nhUtkwStat, 0, sizeof(nhUtkwStat));
}
#endif

// Returns the first row the caller still draws one by one (Renderer_drawSpritePartExt): 0 = refused before drawing,
// n = every row taken, or head + 1 = only the first non-clipped row taken (unlisted multi-piece or a piece refusal).
// Later rows go back uncommitted and undrawn, so their own brackets follow the ordinary path.
NX_M0B_COLD int32_t CtrM0b_utkWaverSplit(Renderer* renderer, int32_t spriteIndex, int32_t subimg, float left,
                                         float width, uint32_t colour, float alpha, int32_t n, const float* tops,
                                         const float* xs, const float* ys) {
    if (__builtin_expect((CtrNeonX_mask & NH_UTK_WAVER) == 0, 0)) return 0;
    NxState* nx = nxState;
    if (__builtin_expect(nxUtkDirectLive(nx, renderer) && n > 0 && n <= 640, 0)) {
        int32_t tpagIndex = Renderer_resolveTPAGIndex(renderer->dataWin, spriteIndex, subimg);
        if (tpagIndex < 0) return n;
        return nxUtkDirect(nx, renderer, tpagIndex, left, width, colour, alpha, n, tops, xs, ys);
    }
    nhUtkwStat.calls++;
    if (renderer == nullptr || renderer->dataWin == nullptr || renderer->runner == nullptr || n <= 0 || n > 640) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 1; return 0;
    }
    if (renderer->vtable->drawSpritePart != m0bFastPart && renderer->vtable->drawSpritePart != m0bFastCoverPart) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 2; return 0;
    }
    M0b* m = m0bState;
    if (m == nullptr || !m->composed || m0bMode != M0B_PLACED || m->refused != 0 ||
        m0bUniform != 0 || m0bUncut != 0 || m0bFastUn.on != 0 || m0bNoEmpty != 0 ||
        m->backend != &CtrPlace_emitter || !CtrRenderer_bsAppBound(renderer)) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 3; return 0;
    }
    if (m0bQuietOn != 0 && !(alpha >= 0.0625f)) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 4; return 0;
    }
    DataWin* dw = renderer->dataWin;
    int32_t tpagIndex = Renderer_resolveTPAGIndex(dw, spriteIndex, subimg);
    if (tpagIndex < 0) return n; // every row's Renderer_drawSpritePartExt returns early
    if ((uint32_t) tpagIndex >= dw->tpag.count) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 5; return 0;
    }
    const TexturePageItem* tpag = &dw->tpag.items[tpagIndex];
    if (tpag->texturePageId >= 0) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 6; return 0;
    }
    if (m0bFastCover(m, tpagIndex)) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 7; return 0;
    }
    // Clip all rows identically to Renderer_drawSpritePartExt (xscale=yscale=1, height=1).
    uint32_t count = 0;
    int32_t head = 0; // the first row drawn (rows clipped away make no call on the stock path either)
    for (int32_t k = 0; k < n; k++) {
        float l = left, t = tops[k], w = width, h = 1.0f, x = xs[k], y = ys[k];
        if (tpag->targetX > l) {
            float off = tpag->targetX - l;
            x += off;
            w -= off;
            l = 0.0f;
        } else {
            l -= tpag->targetX;
        }
        if (tpag->targetY > t) {
            float off = tpag->targetY - t;
            y += off;
            h -= off;
            t = 0.0f;
        } else {
            t -= tpag->targetY;
        }
        if (w > tpag->sourceWidth - l) w = tpag->sourceWidth - l;
        if (h > tpag->sourceHeight - t) h = tpag->sourceHeight - t;
        if (w <= 0.0f || h <= 0.0f) continue;
        if (count == 0) head = k;
        nhUtkwRows[count].sx = l;
        nhUtkwRows[count].sy = t;
        nhUtkwRows[count].sw = w;
        nhUtkwRows[count].sh = h;
        nhUtkwRows[count].x = x;
        nhUtkwRows[count].y = y;
        count++;
    }
    if (count == 0) return n;
    // Dynamic surface sprites (tpagIndex >= originalTpagCount, checked by Prep) always have M0B_BOX_UNPROVED ->
    // COMPOSE_BOUNDS_UNKNOWN with zero box in m0bPartBox -> m0bDrawRoom -> CtrRenderer_m0bDrawPC.
    static const ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0 };
    const float zeroBox[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    M0bFastAsk ask;
    ask.alpha = m0bAlphaByte(alpha);
    ask.ink = 0;
    if (m0bFastAskOf(m, renderer, M0B_FAST_AS(COMPOSE_CALL_SPRITE, COMPOSE_BOUNDS_UNKNOWN), tpagIndex,
                     zeroBox, nhUtkwRows[0].x, nhUtkwRows[0].y, true, &ask) != M0B_FAST_OK) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 8; return 0;
    }
    if (!CtrNeonX_utkWaverPrep(renderer, (const void*) BS_IN->drawSpritePart, ask.inst, tpagIndex)) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 9; return 0;
    }
    ComposeClassState cls = m->cls;
    ComposeResolved res0;
    Compose_resolve(&m->frame, &ask.site, ask.instance, &ask.op, &target, &cls, m->sequence, &res0);
    if (m->readCoverLive && (res0.observerMissing || res0.observerUnknown)) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 10; return 0;
    }
    if (res0.count == 0 || res0.count > 2 || res0.landed != 0 ||
        (res0.writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_REFUSED)) != 0 ||
        (m->extendAny && m0bRuleExtends(m->extends, res0.resolver) &&
         Compose_caseExtend(m->admission.interval, res0.resolver) != COMPOSE_EXTEND_NONE)) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 11; return 0;
    }
    CtrPlaceDraw draw;
    if (!m0bFastDrawOf(m, &res0, &ask, &draw) || draw.extend != 0) {
        nhUtkwStat.fallback++; nhUtkwStat.lastReason = 12; return 0;
    }
    ComposePiece pieces[2];
    memcpy(pieces, res0.pieces, sizeof(ComposePiece) * res0.count);
    if (res0.count == 2) {
        if (pieces[0].panel == pieces[1].panel &&
            pieces[0].clipRect.x0 < pieces[1].clipRect.x1 && pieces[1].clipRect.x0 < pieces[0].clipRect.x1 &&
            pieces[0].clipRect.y0 < pieces[1].clipRect.y1 && pieces[1].clipRect.y0 < pieces[0].clipRect.y1) {
            nhUtkwStat.fallback++; nhUtkwStat.lastReason = 13; return 0;
        }
    }
    // If no two_endpoint resolver is active on this frame and row 0 took the default placement with
    // zero observerMissing/observerUnknown, Compose_resolve never reads op.x/op.y for UNKNOWN bounds
    // and Compose_commit is idempotent (save sequence). Otherwise resolve and commit every row in order.
    bool twoActive = false;
    for (uint32_t ti = 0; ti < 8u; ti++) {
        if (m->frame.two[ti][0] != 0.0f || m->frame.two[ti][1] != 0.0f ||
            m->frame.two[ti][2] != 0.0f || m->frame.two[ti][3] != 0.0f) {
            twoActive = true;
            break;
        }
    }
    bool uniformNoChain = (res0.resolver == 0xFFFFu && res0.status == COMPOSE_RESOLVED_DEFAULT &&
                           res0.observerMissing == 0 && res0.observerUnknown == 0 && !twoActive);
    if (uniformNoChain) {
        res0.sequence = m->sequence + count - 1u;
        Compose_commit(&cls, &m->frame, &res0);
        res0.sequence = m->sequence;
        nhUtkwStat.uniformCalls++;
    } else {
        Compose_commit(&cls, &m->frame, &res0);
        for (uint32_t k = 1; k < count; k++) {
            ask.op.x = nhUtkwRows[k].x;
            ask.op.y = nhUtkwRows[k].y;
            ComposeResolved rk;
            Compose_resolve(&m->frame, &ask.site, ask.instance, &ask.op, &target, &cls, m->sequence + k, &rk);
            if (m->readCoverLive && (rk.observerMissing || rk.observerUnknown)) {
                nhUtkwStat.fallback++; nhUtkwStat.lastReason = 14; return 0;
            }
            if (rk.count != res0.count || rk.landed != 0 ||
                (rk.writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_REFUSED)) != 0 ||
                (m->extendAny && m0bRuleExtends(m->extends, rk.resolver) &&
                 Compose_caseExtend(m->admission.interval, rk.resolver) != COMPOSE_EXTEND_NONE) ||
                memcmp(pieces, rk.pieces, sizeof(ComposePiece) * res0.count) != 0) {
                nhUtkwStat.fallback++; nhUtkwStat.lastReason = 15; return 0;
            }
            Compose_commit(&cls, &m->frame, &rk);
        }
    }
    draw.moves = (const CtrPlaceMove*) pieces;
    draw.list = nullptr;
    m->placeDraw = draw;
    m->groupLast = 0;
    uint32_t got = m->backend->beginDraw(renderer, &m->placeDraw);
    bool refused = false;
    bool headOnly = false;
    if (got == CTR_PLACE_WHOLE) {
        CtrNeonX_utkWaverEmit(renderer, tpagIndex, nhUtkwRows, count, colour, alpha);
    } else if (got != CTR_PLACE_WHOLE_NONE) {
        // A listed set is already certified as a whole by beginDraw. On the piece path only a single piece
        // is safe to batch: if piece 1 refuses after piece 0 emitted, those extra rows cannot be undone.
        headOnly = res0.count > 1 && count > 1;
        for (uint32_t pk = 0; pk < res0.count; pk++) {
            CtrPlacePiece p;
            m0bRulePiece(&pieces[pk], &p);
            uint32_t pgot = m->backend->piece(renderer, &p);
            if (pgot == CTR_PLACE_EMIT) {
                if (headOnly) {
                    const NxWaverRow* row = &nhUtkwRows[0];
                    BS_IN->drawSpritePart(renderer, tpagIndex, row->sx, row->sy, row->sw, row->sh, row->x, row->y,
                                          1.0f, 1.0f, 0.0f, 0.0f, 0.0f, colour, alpha);
                } else {
                    CtrNeonX_utkWaverEmit(renderer, tpagIndex, nhUtkwRows, count, colour, alpha);
                }
            } else if (pgot >= CTR_PLACE_NO_GROUP) {
                M0bFastDraw fd;
                memset(&fd, 0, sizeof(fd));
                fd.a = ask;
                fd.d.res = res0;
                m0bFastRefused(m, renderer, &fd, pgot, pk);
                refused = true;
                break;
            }
        }
    }
    m->backend->endDraw(renderer);
    m->placeDraw.moves = nullptr;
    uint32_t drawn = count;
    if (__builtin_expect(refused || headOnly, 0)) {
        // Only the head was taken. The speculative class state includes later rows, so replace it with the
        // head's answer at its original sequence. The caller will now ask each later row itself.
        cls = m->cls;
        Compose_commit(&cls, &m->frame, &res0);
        drawn = 1u;
    }
    m->cls = cls;
    m->sequence += drawn;
    m->draws += drawn;
    m->placedDraws += drawn;
    m->placedPieces += drawn * res0.count;
    m0bFast.draws += drawn;
    m0bFast.pieces += drawn * res0.count;
    if (m->boxUnknown == 0) m->boxUnknownFirst = renderer->runner->frameCount;
    m->boxUnknown += drawn;
    if (refused || headOnly) {
        nhUtkwStat.fallback++;
        nhUtkwStat.lastReason = refused ? 17 : 16; // piece refusal / unlisted multi-piece
    } else {
        nhUtkwStat.batched++;
        nhUtkwStat.rows += drawn;
    }
    return refused || headOnly ? head + 1 : n;
}
#endif

// The floor hook already counted the segment. Resolve its own bounds, not the game's line's camera mask:
// the added segment can reach a panel the game's line did not. After a refusal has ended the interval, the full
// entry sends the segment the existing way (m0bPlaceWay), so it goes there.
static NX_M0B_COLD bool nxTryHgSeg(Renderer* r, float x1, float y1, float x2, float y2, float width,
                                  uint32_t c1, uint32_t c2, float alpha) {
    NxState* nx = nxState;
    M0b* m = m0bState;
    M0bTc* t = m0bTc;
    if (!nxIsDeferring() || nx->renderer != r || !nx->curState.plainWorld || nx->logicalArmed ||
        nx->grpOpen || nx->rbFrame || m->refused || m->frame.observersRuntime || m->frame.route != COMPOSE_ROUTE_COMPOSED)
        return false;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, M0B_LINE(width), M0B_LINE(width), x1, y1, x2, y2);
    q.ends = m0bTcLineEnds(r, x1, y1, x2, y2, width, false);
    TwoCamDrawSite ds = {0};
    m0bTcSite(&q, &ds);
    const Instance* inst = (const Instance*)ds.instance;
    if (!inst || ds.site.object != (uint32_t)m0bHg.body || m0bTcExcTracked(m, (uint16_t)ds.site.object)) return false;
    ComposeOperands op;
    if (!m0bTcOperands(&ds, &op) || q.excFault) return false;
    ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0u };
    ComposeResolved res;
    Compose_resolve(&m->frame, &ds.site, inst->instanceId, &op, &target, &m->cls, t->seq - 1u, &res);
    if ((res.status != COMPOSE_RESOLVED_OK && res.status != COMPOSE_RESOLVED_CULLED) ||
        res.clears || res.source != COMPOSE_SOURCE_NONE || res.observers ||
        (res.writes & COMPOSE_WRITE_REFUSED) || res.count > TWOCAM_MAX ||
        res.resolver == 0xffffu || Compose_caseExtend(m->frame.interval, res.resolver) != COMPOSE_EXTEND_NONE)
        return false;
    // The resolver already removed any waiting Top copy. A surviving gated piece still draws.
    TwoCamCamera cams[TWOCAM_MAX] = {0};
    for (uint32_t k = 0; k < res.count; ++k) {
        const ComposePiece* p = &res.pieces[k];
        if (p->op != COMPOSE_OP_TRANSLATE || p->panel >= COMPOSE_PANELS || p->alpha != 255u ||
            (p->flags & (COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_REPEAT)) ||
            (p->panel == COMPOSE_PANEL_TOP && (p->clipRect.x0 < 40 || p->clipRect.x1 > 360)) ||
            !(p->dx >= -32768 && p->dx <= 32767 && p->dy >= -32768 && p->dy <= 32767) ||
            (float)(int16_t)p->dx != p->dx || (float)(int16_t)p->dy != p->dy) return false;
        cams[k] = (TwoCamCamera){ .on = 1, .panel = p->panel, .dx = (int16_t)p->dx, .dy = (int16_t)p->dy,
            .clip = { p->clipRect.x0, p->clipRect.y0, p->clipRect.x1, p->clipRect.y1 } };
    }
    if (res.count) {
        if (nx->cmdN >= NX_MAX_CMDS) return false;
        uint8_t tag = nxAddCustomSet(nx, cams, res.count);
        if (!tag) return false;
        uint32_t ci = nx->cmdN++;
        NxCmd* cmd = &nx->cmds[ci];
        *cmd = (NxCmd){ .op = NX_OP_LINE_COLOR, .color = c1, .tpag = (int32_t)c2,
                       .a = x1, .b = y1, .c = x2, .d = y2, .e = width, .h = alpha };
        nxPushMask(cmd, tag);
        nxBucketPush(nx, ci, cmd->op, cmd->mask, cmd->customIdx);
    }
    // Keep the full-entry fallback's class and landing state untouched until the whole draw is accepted.
    Compose_commit(&m->cls, &m->frame, &res);
    if (res.landed) m0bTcLand(&ds);
    m->sequence = t->seq;
    CtrNeonX_clearUtkRun();
    return true;
}

#endif // NEONX_ACTIVE
