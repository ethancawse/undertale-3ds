// ===[ Two cameras: the adapter's camera frame ]===
// A CTRPORT_TWOCAM build only (an m0b + drawpath lab build); included by ctr_m0b.inc after ctr_m0b_fast.inc. With
// compose_twocam = 1 (an --ini line, or settings.ini's), a composed frame of mode 9 on backend 2 is drawn through the
// frame's camera set (engine/src/twocam/twocam.h): every draw of the application image goes once through the
// cameras that are on, each a put of the draw path's (source/ctr_drawpath_twocam.inc), and the GPU clips each to its
// camera's rows. The cameras' clips split the PC rows between the panels (twocam.h, TwoCam_fromPlace): a row shows
// on one panel, never on both (a close seam's gap rows, which the composer shows on both, excepted). No camera shows
// a draw everywhere by default: the set is the composer's place this frame (Compose_cameraPlace), never a mask.
//
// What leaves the cameras, each counted (m0bTcReport, at the battle's end):
//   - a frame the frame hook refuses (TwoCam_frameHook's class), or with no camera place: today's per-draw route;
//   - a frame whose camera set the draw path cannot draw (a put refused, the projection not the game's): from that
//     draw on, today's per-draw route (the frame's own full entries, kept at its start);
//   - with the frame hook's drawHookOn, a draw whose answer is not the cameras as they are: its pieces (moved,
//     clipped, alpha) through the place backend's brackets, one CtrPlacePiece a camera; the composer's own pieces for
//     an answer with `route`, a fill or an extend (the producer's geometry for those is the composer's).
// A draw to a surface is drawn as the game asked; a clear takes the cameras' set off first.
//
// Holds (ctr_m0b_hold.inc, whose lines are not touched): the frame's draw count goes in m->sequence at its end, before
// m0bhDone reads it, as the full entries count it; a held frame's record (m0bh in front of these entries) gets every
// run position and every strip by the full way (the batch, run and strip entries see m0bh in front).
//
// The runner's plain runs: a camera run draws its positions with the renderer's own run (CtrFbr_plainBatch and
// CtrFbr_plainAt on the Old's fine path, below fbrtall's strip test: the strip is not in front under cameras, and
// that test refused the first ember the strip would keep, which ended the object's runs for the frame), and a
// position the batch stops at by itself is asked of plainAt and the batch goes on, as m0bRunCall does. A batch's
// positions are their drawables (CtrUtk_batchAt), never the running instance: inside the runner's batch that is null.
//
// Everything is late text's .text_twocam (late_reserve.ld), after every unit before it; state is heap.
#include "twocam/twocam.h"
#include "twocamspec/twocamspec.h"
#include "ctr_twocam_quick.h"
#include "ctr_gpu_twocam.h"

#define M0B_TC_CODE __attribute__((noinline, section(".text_twocam")))
// The cameras' constants and an inline function's out-of-line copy (GCC's choice at -Os) go with the cameras' code in
// late_reserve.ld's .late.twocam (.rodata_twocam, .text_twocam), never in the composer's late text.
// So do this file's T1 constants (ctr_t1_log.h's CTR_T1_RO and CTR_T1_FILE, put back at its end).
#define M0B_TC_ASIDE __attribute__((section(".text_twocam")))
#define M0B_TC_RO __attribute__((section(".rodata_twocam")))
// compose.h's site key stays inline everywhere, as in a build without the cameras (their four calls made GCC keep one
// out-of-line copy in the composer's late text).
static inline uint32_t Compose_siteKey(const ComposeSite* site) __attribute__((always_inline));
#ifdef CTR_T1_LOG_H
static const char m0bTcT1File[] M0B_TC_RO = "T1 " __FILE_NAME__;
#undef CTR_T1_RO
#undef CTR_T1_FILE
#define CTR_T1_RO M0B_TC_RO
#define CTR_T1_FILE m0bTcT1File
#endif
static const char m0bTcCompiledOut[] M0B_TC_RO = " (compiled out)";
static const char m0bTcSlotFmt[] M0B_TC_RO = " %u";
static const char m0bTcAfterPiece[] M0B_TC_RO = ", after an earlier piece of the draw was drawn";

void CtrDrawpath_twocamBegin(Renderer* renderer, const TwoCamPair* pair);
bool CtrDrawpath_twocamUse(Renderer* renderer, uint8_t mask);
bool CtrDrawpath_twocamUseCustom(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b);
int32_t CtrDrawpath_twocamDual(Renderer* renderer);
uint8_t CtrDrawpath_twocamIn(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b);
uint8_t CtrDrawpath_twocamCustomIn(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b);
bool CtrDrawpath_twocamUseInk(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b);
uint32_t CtrDrawpath_twocamQuickPC(Renderer* renderer, int32_t item, float x, float y, const float* f, float alpha, float* pc,
                                   CtrTcqMemo* memo);
// (QuickPC's answer, or past its COLD or SYM refusal one DrawPC's own tests settle; ctr_renderer.c)
__typeof__(CtrDrawpath_twocamQuickPC) CtrDrawpath_twocamQuickTight;
uint32_t CtrDrawpath_twocamQuickPart(Renderer* renderer, int32_t item, const float* part, float x, float y, float xs, float ys, float alpha,
                                     float* pc);
void CtrDrawpath_twocamQuickInner(Renderer* renderer, const float* pc, float* inner);
// The part and edge-settle adapter halves are in their own late area, .text_camdraw (late_reserve.ld's
// post-camera areas): the camera area keeps only their calls.
#define M0B_CD_CODE __attribute__((noinline, section(".text_camdraw")))
#if defined(CTRPORT_LEVER1)
bool CtrLever1_sided(const Renderer* renderer);
#endif
void CtrDrawpath_twocamClose(Renderer* renderer);
void CtrDrawpath_twocamTake(uint32_t out[2]);
uint32_t CtrDrawpath_twocamSure(Renderer* renderer, const CtrPlacePiece* pieces, uint32_t n, uint32_t* at, uint32_t* undecided);
bool CtrDrawpath_twocamSideCut(Renderer* renderer, CtrPlacePiece* p);
bool CtrDrawpath_twocamSettle(Renderer* renderer);
#ifdef CTRPORT_DRAWCHECK
void CtrDrawpath_twocamCheckBegin(Renderer* renderer, const CtrPlaceDraw* draw, const CtrPlacePiece* pieces);
void CtrDrawpath_twocamCheckEnd(Renderer* renderer, const CtrPlacePiece* pieces, uint32_t n);
#endif

// The renderer's own run, below the split's wrappers (see the top).
#if defined(UTK_PLAIN_RUNS) && defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && defined(__3DS__)
bool CtrFbr_plainAt(Renderer* renderer, float x, float y);
int32_t CtrFbr_plainBatch(Renderer* renderer, const float* xy, int32_t n);
#define M0B_TC_PLAIN_AT(renderer, x, y) CtrFbr_plainAt((renderer), (x), (y))
#define M0B_TC_PLAIN_BATCH(renderer, xy, n) CtrFbr_plainBatch((renderer), (xy), (n))
#else
#define M0B_TC_PLAIN_AT(renderer, x, y) __real_CtrUtk_plainAt((renderer), (x), (y))
#define M0B_TC_PLAIN_BATCH(renderer, xy, n) __real_CtrUtk_plainBatch((renderer), (xy), (n))
#endif

// Hyper Goner's hooks (at this file's end). A camera frame: m0bTcFrame puts
// them last (m0bTcHgArm: the composer's m0bHgFrame, then ctr_m0b_hgargs.inc's m0bHgOver), the ray's through m0bTcHgRay
// and m0bTcHgSeg; m0bTcFall puts them in front of the full entries (m0bTcHgFell). A frame m0bTcFrame refuses at its
// start: the floor's line and the cover's clear entries under m0bHeatFrame's m0bHgFrame (m0bTcHgRefused). The
// composer's m0bHgFrame is reached by its assembler name: the call adds no call-graph edge to the composer's code, so
// its function order stays as it was.
typedef struct M0bTc M0bTc;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
static bool nxTakesObservers(const M0b* m, const Bs* bs);
static bool nxShouldBumpCacheGen(const M0b* m, const M0bTc* t);
static void nxBeginFrame(M0bTc* t, M0b* m, Bs* bs, RendererVtable* o);
static void nxReport(int16_t room, int16_t group);
static int32_t nxTryBatch(Renderer* r, const float* xy, int32_t n);
static int32_t nxTryRunAt(Renderer* r, float x, float y, float ang, int32_t turned);
#if defined(CTRPORT_TARGET_O3DS) && !defined(CTRPORT_DRAWCHECK)
// The quick laser fight's identity frames (Old's builds; the part entry below
// m0bTcDrawSpritePart): the frame's ask of the specials (nxIdAsk, ctr_neonx_m0b.inc), whose take is the frame's owner
// decision (nxBeginFrame), for the quick flight alone (z_battlesplit.c bsQuickIdScope, by the quick latch there).
#define M0B_TC_ID 1
static void nxIdAsk(const M0b* m, const Bs* bs);
static inline bool bsQuickIdScope(const M0b* m, const Bs* bs);
#endif
#if defined(CTRPORT_STRIPFRONT)
static uint32_t nxTryStrips(Renderer* r, int32_t tpag, const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha);
#endif
static void nxDrawSpritePart(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                             float x, float y, float xs, float ys, float ang, float px, float py,
                             uint32_t color, float alpha); static __typeof__(nxDrawSpritePart) nxDrawSpritePartPlain;
// The cameras' own table (Neon-X's frame: its copy under its entries, ctr_neonx_m0b.inc) and its give-back at a fall.
static RendererVtable* nxCamTable(const Bs* bs);
static void nxRelinquish(Bs* bs);
static void nxDirect(Renderer* r, bool after); // (a draw through the full entries in a recorded frame: m0bTcHgSeg)
static bool nxTryHgSeg(Renderer* r, float x1, float y1, float x2, float y2, float width,
                       uint32_t c1, uint32_t c2, float alpha);
#define M0B_TC_CAM_TABLE(bs) nxCamTable(bs)
#define M0B_TC_NX_FALL(bs) nxRelinquish(bs)
#define M0B_TC_NX_DIRECT(r, after) nxDirect(r, after)
#define M0B_TC_NX_HG_SEG(...) nxTryHgSeg(__VA_ARGS__)
#else
#define M0B_TC_CAM_TABLE(bs) (&(bs)->outer)
#define M0B_TC_NX_FALL(bs) ((void) 0)
#define M0B_TC_NX_DIRECT(r, after) ((void) 0)
#define M0B_TC_NX_HG_SEG(...) false
#endif
#if defined(ENABLE_WAD16) && defined(__3DS__)
static void m0bOmegaFxFell(M0b* m); // (a fall inside an Omega ray's continuation: nothing drawn there, ctr_m0b.inc)
#define M0B_TC_OFX_FELL(m) m0bOmegaFxFell(m)
#else
#define M0B_TC_OFX_FELL(m) ((void) 0)
#endif
static void m0bTcHgArm(M0bTc* t, M0b* m, RendererVtable* o, const Runner* runner);
static void m0bTcHgRay(Renderer* r, float x1, float y1, float x2, float y2, float width, uint32_t c1, uint32_t c2, float alpha);
static void m0bTcHgSeg(Renderer* r, float x1, float y1, float x2, float y2, float width, uint32_t c1, uint32_t c2, float alpha);
static void m0bTcHgFell(M0bTc* t, RendererVtable* o, M0bHgRectFn hr, M0bHgLineFn hl, M0bHgSpriteFn hs);
static void m0bTcHgRefused(int32_t group, RendererVtable* o);
void m0bTcHgFrameAt(M0b* m, RendererVtable* o, const Runner* runner) __asm__("m0bHgFrame");
// The three are called through this table (at this file's end, in the appended area's text): a load the compiler
// cannot fold, so m0bTcFrame and m0bTcFall gain no callee. A new callee changes the order the unit's functions are
// compiled in, and with section anchors the order its statics are placed in (every composer
// function addressing a moved static changes its code).
#if defined(__3DS__)
#define M0B_TC_HG_GO __attribute__((section(".rodata_hgcam_in_text")))
#else
#define M0B_TC_HG_GO
#endif
typedef struct {
    void (*arm)(M0bTc* t, M0b* m, RendererVtable* o, const Runner* runner);
    void (*fell)(M0bTc* t, RendererVtable* o, M0bHgRectFn hr, M0bHgLineFn hl, M0bHgSpriteFn hs);
    void (*refused)(int32_t group, RendererVtable* o);
} M0bTcHgGo;
static const volatile M0bTcHgGo m0bTcHgGo M0B_TC_HG_GO;
enum { M0B_TC_FALLS = 6, M0B_TC_FALL_OBSERVERS = 4, M0B_TC_FALL_NO_STATE = 5 }; // why a frame went back (m0bTcFallNames)
static const char m0bTcFallNames[M0B_TC_FALLS][40] M0B_TC_RO = { "the draw path refused the cameras' set", "no camera place",
                                                          "the frame hook refused the frame", "the cameras' set has no camera",
                                                          "the scene has declared observers", "the cameras' state was not allocated" };
// Each fall's class on its M0B_TWOCAM_FALL line (fallscan, tools/analysis/fallback_table.json): only a scene
// with declared observers falls by design (an observer's read needs committed pieces, and a camera frame commits none);
// the others mean something is missing on the path.
static const char m0bTcFallClass[M0B_TC_FALLS][11] M0B_TC_RO = { "unexpected", "unexpected", "unexpected", "unexpected", "expected", "unexpected" };
// Why a fast answer (the lean hooks, m0bTcRunAskH3) went to the full ask although its cache had an entry
// (no fallback is silent; the m0btc-h4 line prints them as declined(...)): row, a cached
// INSTANCE_ROW branch with no mask; landed, a landed instance whose landed answer has no plain mask (pieced or custom,
// Glyde's shot); latch, the unlanded latch's guard (cold latch, a tracked object, the box unknown or at
// the land row); bounds, a rule's rows (CALL_BOUNDS, or an INSTANCE_ROW branch's margin) not proved, or a rule on a part;
// margin, a site's margin not proved; reflect, a REFLECT part's interior or copies not proved; stay, a stay keep's top (its
// box may hold the view). A cache miss is leanMissMiss and an unsited draw leanMissSited, not declines.
enum { M0B_TC_DECLINE_ROW, M0B_TC_DECLINE_LANDED, M0B_TC_DECLINE_LATCH, M0B_TC_DECLINE_BOUNDS, M0B_TC_DECLINE_MARGIN,
       M0B_TC_DECLINE_REFLECT, M0B_TC_DECLINE_STAY, M0B_TC_DECLINES };
enum {
    M0B_TC_STRIP_FULL, M0B_TC_STRIP_NO_HOOK, M0B_TC_STRIP_L6B_OFF, M0B_TC_STRIP_MODE, M0B_TC_STRIP_ONE,
    M0B_TC_STRIP_H2_OFF, M0B_TC_STRIP_WORLD, M0B_TC_STRIP_UNSITED, M0B_TC_STRIP_MISS, M0B_TC_STRIP_UNLANDED,
    M0B_TC_STRIP_ROW, M0B_TC_STRIP_LANDED, M0B_TC_STRIP_LATCH, M0B_TC_STRIP_BOUNDS, M0B_TC_STRIP_MARGIN,
    M0B_TC_STRIP_MASK, M0B_TC_STRIP_TRACKED, M0B_TC_STRIP_SET, M0B_TC_STRIP_GEOMETRY, M0B_TC_STRIP_BOX,
    M0B_TC_STRIP_EDGE, M0B_TC_STRIP_OVERLAP, M0B_TC_STRIP_COPIES, M0B_TC_STRIP_CAPACITY, M0B_TC_STRIP_STAY, M0B_TC_STRIP_REASONS
};
// What became of a draw the excursion rule names (m0bTcLeanExc, H19 EXC_LEAN; the m0btc-exc line): taken, and of those
// observed on the Bottom; else asked the whole way (TwoCam_askDraw, the stock full ask) because the draw's state, its
// Step sample, its branch's mask, its landing, the quick box, a stay twin, the margin, a dual camera's edge or its
// Bottom observation was not proved; `fell`: taken but the draw path refused the cameras' set (the frame's fall).
enum { M0B_TC_EXC_TAKEN, M0B_TC_EXC_OBSERVED, M0B_TC_EXC_STATE, M0B_TC_EXC_SAMPLE, M0B_TC_EXC_MASK, M0B_TC_EXC_UNLANDED, M0B_TC_EXC_QUICK,
       M0B_TC_EXC_STAY, M0B_TC_EXC_MARGIN, M0B_TC_EXC_EDGE, M0B_TC_EXC_BOTTOM, M0B_TC_EXC_FELL, M0B_TC_EXCS };
typedef struct {
    uint32_t frames, draws, clears, surfaces;       // camera frames, their draws (runs' positions included), clears, surface draws
    uint32_t answered, plain, pieced, routed, none; // draws the draw hook answered: as the cameras (plain), as pieces, routed, nowhere
    uint32_t today;     // routed draws the composer sent the existing way: drawn by the cameras as they are (m0bTcToday)
    uint32_t fellDraws; // draws after a frame went back to its full entries (the falling draw is in `draws`)
    uint32_t refusedPieces, opens;
    // the pre-pass of a PIECES draw (CtrDrawpath_twocamSure): draws whose top clips were cut to the target's
    // columns (the side-column fallback), draws that sent their frame to its full entries before any piece was drawn,
    // and pieces the pre-pass could not decide that the draw path then refused (each with an UNEXPECTED line)
    uint32_t sideCut, preFell, lateRefused;
    uint32_t lingers; // lingering copies asked in a live camera frame (m0bTcLingerBegin; m0bl's counts say which were drawn)
    // the kept last draw (m0bTcRetainSprite, m0bTcRetainRect): camera frames with the slot open, and their draws the
    // composer's per-draw entries took for it: the row's objects' drawSprite calls, the fill row's objects' rectangles
    uint32_t retainFrames, retainSprites, retainFills;
    uint32_t slots[TWOCAM_MAX]; // camera draws by camera slot: each drawn draw's mask bits (set draws, run positions, pieces)
    uint32_t switches;          // mask changes between two consecutive camera draws of a frame (m0bTcCam)
    uint32_t refusedFrames[TWOCAM_REFUSE_CLASSES]; // by TwoCam_frameHook's class
    uint32_t falls[M0B_TC_FALLS];
    // strip runs (m0bTcStrips) by way, and their strips (L6's take count): [0] L6 took the run, [1] L6
    // refused it, [2] L3s's loop (compose_twocam = 2), all three the lean run; [3] each strip through the camera part
    // entry (the draw hook on, a draw in its full entry, the set refused, or a build with the draw check)
    uint32_t stripRuns[4], stripN[4];
    uint32_t stripDual; // direct hit declined so each strip can choose its dual camera's put by ink
    uint32_t stripReasons[M0B_TC_STRIP_REASONS];
    // L6b's (ctr_drawpath_twocam.inc, CTR_TC_L6B_OUT, the same order): runs it took; its strips across tiles, to partEmit,
    // to their own call, culled whole, from a seam copy; its check's strips compared, differing, not comparable; then
    // the runs dpL6bRun refused, fractional-alpha runs, incomparable strips by cause, and L6 dispatch refusals.
    uint32_t l6b[25];
    // Hunt #4 (H2 + H3) diagnostics:
    uint32_t leanHits, leanObjHits, leanKeyHits, leanRowHits, leanCbHits, leanRefHits, leanUnlandHits;
    uint32_t leanMissSited, leanMissUnland, leanMissMiss;
    uint32_t batchHits, batchScanHits, batchRuleHits, batchUnlandHits, batchCustom, runCustom;
    uint32_t h3Refused; // H3 answers whose set the draw path refused (the run or batch goes the ordinary way)
    uint32_t boxUnknown; // fast answers asked because the full ask's box is UNKNOWN (m0bTcSpriteRows, m0bTcPartYBounds)
    uint32_t quickRows;  // sprite row tests the quick outer box settled, no box asked (m0bTcSpriteRows)
    uint32_t declined[M0B_TC_DECLINES]; // fast answers declined to the full ask, by guard (M0B_TC_DECLINE_*)
    // Draws (a run's groups counted once) whose set a dual camera put by their ink (m0bTcUseInk, m0bTcRunGroup), and the
    // boxes DrawPC was asked for it (m0bTcInkOf, m0bTcPosInk); the quick asks by what they came to (CTR_TCQ_*: TAKEN
    // settled the put without DrawPC, each other reason asked it).
    uint32_t inkDraws, inkBoxes;
    uint32_t quick[CTR_TCQ_WHYS];
    uint32_t exc[M0B_TC_EXCS]; // the excursion rule's draws (M0B_TC_EXC_*)
} M0bTcCount;
#define M0B_TC_OBJ_SLOTS 128u
#define M0B_TC_KEY_SLOTS 64u
#define M0B_TC_RULE_SLOTS 32u
typedef struct {
    uint32_t gen;
    uint32_t objCall;   // object | (ev << 16) | (call << 24)
    uint8_t mask;       // plain mask (for needsLanded: landed mask, or 0 if landed is pieced)
    uint8_t placeFlags; // bits 0..4: place (0..31); bit 5 (0x20): needsLanded; bit 6 (0x40): isReflect; bit 7 (0x80): hasUnland
    uint8_t extra;      // bit 0: needsMarginGuard (bTop > viewY + pad); bit 1: a stay keep's (TWOCAM_KEEP_STAY: the top, need 5)
    uint8_t pad;
} M0bTcObjCache;
typedef struct {
    uint32_t gen;
    uint32_t key;
    uint16_t object;
    uint8_t mask;
    uint8_t placeFlags; // bits 0..4: place (0..31); bit 5 (0x20): needsLanded; bit 6 (0x40): isReflect; bit 7 (0x80): hasUnland
    uint8_t extra;      // bit 0: needsMarginGuard; bit 1: a stay keep's
    uint8_t pad[3];
} M0bTcKeyCache;
typedef struct {
    uint32_t gen;
    uint32_t objCall;
    uint32_t key;
    uint8_t kind;       // 0: empty; TWOCAM_RULE_* (1 INSTANCE_ROW, 2 CALL_BOUNDS, 3 EXCURSION); 0xFF: negative (not cacheable)
    uint8_t callWide;   // 1: match objCall only; 0: match objCall + key
    uint8_t straddle;
    uint8_t marginMask; // bit b: branch b needs margin guard
    uint8_t stay, wait; // EXCURSION: bit b, branch b's placement has a stay twin / waits on the landing (TwoCamFastRule)
    uint8_t pad[2];
    uint8_t mask[4];
    uint8_t place[4];
    float line0;
    float line1;
} M0bTcRuleCache;
typedef struct {
    uint32_t gen;
    uint8_t ok;
    uint8_t landedMask;
    uint8_t unlandedMask;
    uint8_t pad;
    float landY; // viewY + (minLandRow - 2) * cy
} M0bTcLatchCache;
typedef struct {
    uint32_t gen;
    uint32_t objCall;
    uint32_t key;
    uint8_t flags;   // bit 0: callWide; bit 1: needsLanded
    uint8_t place;   // 0..31
    uint8_t mask;    // slot mask for m0bTcCam
    uint8_t customN; // 1..TWOCAM_MAX
    TwoCamCamera custom[TWOCAM_MAX];
} M0bTcCustomCache;
// The counts by epoch: a run of attempts (m0bTcFrame calls) between the adapter's boundaries
// (room or group, stage, the frame count going back, a bench window's edge: z_pacealign.c's cut due, the report, the
// bench's end), with the post-Step frame counts (m0bGameFrame: bench frame A is drawn as A + 1) of its first and last
// attempt and each attempt's class: refused at the start (falls[1..4]), or admitted to the camera entries and at its end
// (m0bTcDone) with a camera-entry request, without one, or fallen back; an admitted frame the report cut is unfinished.
// A request is n.draws: a draw call that reached a camera entry, counted (m0bTcCounted) before its answer, route or
// clip; nothing of what was drawn or shown. Frame counts with no attempt between two are skipped, a second attempt in
// a frame repeated: each epoch keeps last - first + 1 = attempts - repeated + skipped. Said after the report's lines
// (m0bTcEpochSay), never in a measured frame; past M0B_TC_EPOCHS a closed epoch is merged into the last. Heap only;
// no route or draw changes. Work: per attempt m0bTcEpochAsk (the frame count, the pacer's flag through a call, up to
// five compares, a counter; on an epoch's first attempt five counters copied; on a close one epoch copied or added);
// per admitted frame's end m0bTcEpochEnd (up to three compares, an add); per report, the lines (after the report's,
// at battle exit or the bench's end).
enum { M0B_TC_EPOCHS = 8 };
enum { M0B_TC_EP_FIRST, M0B_TC_EP_ROOM, M0B_TC_EP_STAGE, M0B_TC_EP_BACK, M0B_TC_EP_EDGE, M0B_TC_EP_REPORT, M0B_TC_EP_BENCH, M0B_TC_EP_WHYS };
typedef struct {
    uint32_t seq;           // the run's epoch number, from 1
    int32_t first, last;    // the post-Step frame counts of its first and last attempt
    int16_t room, group;
    uint32_t stage;         // m->stage
    uint8_t opened, closed; // why it began and why it ended (M0B_TC_EP_*; FIRST: the run's first epoch)
    uint8_t pending;        // the attempt in `last` is a camera frame whose end (m0bTcEpochEnd) is to come
    uint8_t pad;
    uint32_t attempts, skipped, repeated;
    uint32_t requested, idle, fell, unfinished; // admitted frames by their end: with camera-entry requests, without, fell back
    uint32_t refused[4];    // at the frame's start: no camera place, the frame hook, no camera, declared observers
    uint32_t requests;      // camera-entry requests (n.draws), every attempt's
    uint32_t merged;        // closed epochs added to it while `done` was full
} M0bTcEpoch;
typedef struct {
    M0bTcEpoch open;        // the epoch being counted (attempts 0: none yet)
    M0bTcEpoch done[M0B_TC_EPOCHS];
    uint32_t base[5];       // falls[1..4] and draws when `open` began
    uint32_t frameDraws;    // draws when this frame's attempt began
    uint32_t seq, report;   // the last epoch's number; the last report that said epochs
    uint8_t count;          // closed epochs in `done`
    uint8_t next;           // why the next epoch begins: the last close's (M0B_TC_EP_*)
    uint8_t cause;          // the report's cause, when not the battle's own (M0B_TC_EP_BENCH)
} M0bTcEpochs;
#ifdef M0B_TC_ID
#include "../source/ctr_quick.h"
#endif
typedef struct M0bTc {
    uint8_t live;  // this frame is the cameras'
    uint8_t mask;  // the cameras that are on (TwoCam_onMask)
    uint8_t said[M0B_TC_FALLS]; // lines said this battle per fall: four at most each, so a fall never hides behind another's
    uint8_t saidPre[3]; // UNEXPECTED lines said this battle by the pre-pass's three cases (m0bTcPreSay): the first sixteen each,
    uint8_t preKeys[3]; // and the first of each new cause (preKey: object, reason, undecided) up to sixteen causes each
    uint32_t preKey[3][16];
    uint8_t preFull; // the classes whose cause table is full this room (bit per class): said once (M0B_TWOCAM_PREPASS_FULL)
    uint8_t fell;  // this frame went back to its full entries
    uint8_t inFull; // a draw of this frame is in its full entry (M0B_TC_GO's FULL: m0bTcFullBegin .. m0bTcFullEnd)
    uint8_t camMask; // the mask of the frame's last camera draw (0 before its first), and `camRun` draws with it not yet in n.slots
    uint8_t seenDirty;
    uint8_t inkMask; // a lean hit's mask whose set waits for the draw's ink (M0B_TC_INK: m0bTcInkWay)
    int16_t dual;    // the frame's dual cameras (CtrDrawpath_twocamDual; -1 not yet asked)
    uint32_t camRun;
    uint32_t cacheGen;
    int16_t room, group;
    uint32_t seq;  // the frame's draw number (the draw check's `sequence`; m->sequence at the frame's end)
    TwoCamPair pair;
    RendererVtable full, legacy; // the full entries (m0bViews'), for leaving the cameras; legacy Split's (m->today's)
    TwoCamDrawAnswer answer;
    ComposeSite lastSite;
    M0bTcCount n;
    M0bDraw exc; // m0bExcBefore's draw (excFault, exc, excBox), for the draw whose operands are being asked
    uint16_t seenAdd[COMPOSE_MAX_PLACEMENTS];
    M0bTcObjCache objCache[M0B_TC_OBJ_SLOTS];
    M0bTcKeyCache keyCache[M0B_TC_KEY_SLOTS];
    M0bTcRuleCache ruleCache[M0B_TC_RULE_SLOTS];
    M0bTcLatchCache latchCache[COMPOSE_MAX_PLACEMENTS];
    M0bTcCustomCache lastCustom;
    uint32_t stores;   // the fast tables' writes (m0bTcCacheStore, m0bTcLatchStore, m0bTcRuleTryStore): m0bTcRunAskCb's proof
    CtrTcqMemo* qmemo; M0bTcEpochs ep; M0bHgRectFn hgRect; M0bHgLineFn hgLine, hgCam; uint8_t hgPhase; M0bHgSpriteFn hgSprite; // a run group's quick asks (m0bTcRunGroup), else null; the counts by epoch; this frame's Hyper Goner hooks (m0bTcHgArm) (last: no field moves)
#ifndef CTRPORT_M0B_T1
    uint32_t battleGen; // the lab and -pt forms': the battle state's generation room and group are of (m0bTcFrame's handoff)
#endif
#ifdef M0B_TC_ID
    // The identity frames (m0bTcIdPart): the part entry certified (m0bTcIdCertify) on the table idFront, and the open
    // run (M0bTcIdRun)
    uint8_t idCert;
    RendererVtable* idFront;
    M0bTcIdRun idRun;
#ifndef CTRPORT_M0B_T1
    uint32_t idDirects, idRepeats; // lab and -pt forms: part draws it answered direct, and by a run's repeat (nxReport)
#endif
#endif
} M0bTc;
// Hunt #4's levers in force (twocam.h TWOCAM_LAB_*_OFF): H2 and H3 on unless a fastrow bit turns one off; H3 needs H2
// (H3 alone stores fills no single draw reuses), so H2's off bit turns it off too.
#define M0B_TC_H2 ((TwoCam_labOff & TWOCAM_LAB_H2_OFF) == 0u)
#define M0B_TC_H3 ((TwoCam_labOff & (TWOCAM_LAB_H2_OFF | TWOCAM_LAB_H3_OFF)) == 0u)
// The put fix's quick ink (ctr_twocam_quick.h): on unless compose_twocam_quick = 0 asks DrawPC for every
// ink (the lab's exact arm, the same package; m0bTcQuickOff, declared and parsed above CtrM0b_ini).
#define M0B_TC_QUICK (m0bTcQuickOff == 0)
static M0B_TC_CODE void m0bTcSeenFlush(M0bTc* t) {
    if (t->seenDirty == 0) return;
    if (TwoCam_seenHook != nullptr) TwoCam_seenHook(t->seenAdd);
    memset(t->seenAdd, 0, sizeof(t->seenAdd));
    t->seenDirty = 0;
}
// The frame's camera draws by slot (m0btc's line): draws with the last draw's mask are only added up (a compare and
// an add on the hot path); a different mask puts the run in n.slots and is a switch (the frame's first draw is not).
static M0B_TC_CODE void m0bTcCamFlush(M0bTc* t) {
    for (uint32_t i = 0; TWOCAM_MAX > i; i++)
        if ((t->camMask >> i & 1u) != 0) t->n.slots[i] += t->camRun;
    t->camRun = 0;
}
static inline __attribute__((always_inline)) void m0bTcCam(M0bTc* t, uint8_t mask, uint32_t k) {
    if (__builtin_expect(mask == t->camMask, 1)) {
        t->camRun += k;
        return;
    }
    m0bTcCamFlush(t);
    t->n.switches += t->camMask != 0;
    t->camMask = mask;
    t->camRun = k;
}
static M0bTc* m0bTc M0B_TC_BSS;
// compose_m0b_fastrow's bits for the two cameras (M0B_TC_ARM): 65536 L6b, 8192 with it L6b's check; 16384 and 32768
// hunt #4's off bits; 1024 K (m0bTcKick, below). Each read is masked: the word's other bits (flushcut's 29 and 30, ...)
// are other levers'. (Masks are literals: test_gpu_cache_writers reads them as numbers.)
_Static_assert((TWOCAM_LAB_H2_OFF | TWOCAM_LAB_H3_OFF) == 49152u, "m0bTcArm's 49152 is hunt #4's off bits");
#ifdef CTRPORT_M0B_T1 // the release form reads no fastrow word ("Lab keys in a release"): K is on as built (note:
#define m0bTcKick ((uint8_t) 1) // o2ds Asriel G255 Split holds 1,303 -> 409 a sweep; it asks only after a strip run)
#elif defined(CTRPORT_STRIPFRONT) || defined(CTR_TC_MEASURE)
static uint8_t m0bTcKick;
#endif
static M0B_TC_CODE void m0bTcArm(int p) { // fastrow-bits: 65536 8192 16384 32768 1024
    m0bTcL6b = (uint8_t) ((p & 65536) != 0 ? 1u | ((p & 8192) != 0 ? 2u : 0u) : 0u);
    TwoCam_labOff = (uint32_t) (p & 49152);
    logInfo("m0btc: fastrow %d: hunt4 levers H2=%u H3=%u\n", p, (unsigned) M0B_TC_H2, (unsigned) M0B_TC_H3);
    // (K after the base's line, which keeps its T1 code, ctr_m0b_twocam.inc:255; K's lines are the lab's alone)
#if defined(CTRPORT_STRIPFRONT) && defined(CTRPORT_M0B_T1) // (no reader of this setter here: K stays on)
#elif defined(CTRPORT_STRIPFRONT) // (K's code compiles only with its one caller, the strip run's m0bTcKickEnd below)
    m0bTcKick = (uint8_t) ((p & 1024) != 0);
    logInfo("m0btc: fastrow %d: K=%u\n", p, (unsigned) m0bTcKick);
#else
    if ((p & 1024) != 0) logInfo("m0btc: fastrow %d: K (1024) refused: no strip run in this build (CTRPORT_STRIPFRONT), no K code\n", p);
#endif
}
// K (compose_m0b_fastrow 1024): after a strip run the cameras drew (16 strips
// or more, an alpha byte over 0: Asriel's rainbow), the frame's lists so far go to the GPU, once a frame
// (CtrDrawpath_twocamKick: the set's batch flushed for every camera, the side stream spliced, a list ended; then
// ctr_gpu_twocam.inc's hand-over). The ask comes after the whole run: one run is every camera's (the set draws each
// strip once per camera). Every outcome is counted by name (CtrGpu_twocamKickCount). In a measurement build
// (CTR_TC_MEASURE: twocam, strip run and drawbasepmu; never a ship build) with compose_twocam_ksample = 1, K on/off, each
// camera frame hashes the frame's camera set (two arms whose hashes agree had the same cameras every frame) and samples
// the command ring's and the linear heap's margins (CtrGpu_twocamMargins); m0bTcReport logs both. Off by default
// (about 0.4 kI a camera frame in a replay on PC): picture proofs turn it on in both arms, timing rows leave it off.
uint32_t CtrDrawpath_twocamKick(Renderer* renderer, uint32_t frame);
void CtrGpu_twocamKickCount(uint32_t frame, uint32_t why);
void CtrGpu_twocamKickReport(void);
#ifdef CTR_TC_MEASURE
void CtrGpu_twocamMargins(uint32_t frame);
static uint32_t m0bTcSetHash, m0bTcSetFrames;
static M0B_TC_CODE void m0bTcKickFrame(const M0bTc* t, Renderer* renderer) {
    uint32_t h = m0bTcSetFrames != 0 ? m0bTcSetHash : 2166136261u;
    const uint8_t* b = (const uint8_t*) &t->pair;
    for (uint32_t i = 0; sizeof(t->pair) > i; i++) h = (h ^ b[i]) * 16777619u;
    m0bTcSetHash = h;
    m0bTcSetFrames++;
    CtrGpu_twocamMargins(renderer != nullptr && renderer->runner != nullptr ? (uint32_t) renderer->runner->frameCount : 0u);
}
#endif
#if defined(CTRPORT_STRIPFRONT) // (its only caller's condition, m0bTcStrips: no strip run, no ask; UNDERTALE Old only)
static M0B_TC_CODE void m0bTcKickEnd(Renderer* renderer, uint32_t n, float alpha) {
    if (m0bTcKick == 0) return;
    uint32_t frame = renderer->runner != nullptr ? (uint32_t) renderer->runner->frameCount : 0u;
#ifdef CTR_TC_MEASURE // (the lab: K's whole call timed on the main thread, ctr_gpu_twocam.inc's costs)
    uint64_t t = svcGetSystemTick();
#endif
    CtrGpu_twocamKickCount(frame, n >= 16u && alpha > 0.002f ? CtrDrawpath_twocamKick(renderer, frame) : CTR_GPU_TC_UNASKED);
#ifdef CTR_TC_MEASURE
    CtrGpu_twocamKickCall(frame, svcGetSystemTick() - t);
#endif
}
#endif
// compose_twocam_h9 (lab only, 0 or absent: off): the two-camera levers on their own key, so no
// compose_m0b_fastrow word switches them. 1 the gate (TWOCAM_LAB_H9_GATE40), 2 the kept run
// (TWOCAM_LAB_H9_ASGKEEP), 3 both. A value past 3 is refused UNEXPECTED. (The fastrow bits 2048 and 8388608
// do not switch them: both bits are free.)
// A lever asked for where the build has no code for it (twocam.h TwoCam_labBuilt: New, probe, timing and forced-split
// builds) is logged "=1 (compiled out)": the lever did not run, so no row reads it as on.
static M0B_TC_CODE const char* m0bTcH9Note(uint32_t bit) {
    return (TwoCam_labOn & bit) != 0u && (TwoCam_labBuilt & bit) == 0u ? m0bTcCompiledOut : "";
}
static M0B_TC_CODE bool m0bTcH9Set(int p) {
    if (p < 0 || p > 3) {
        logInfo("m0btc: UNEXPECTED compose_twocam_h9 = %d is not 0..3: refused (stays %d)\n", p,
                ((TwoCam_labOn & TWOCAM_LAB_H9_GATE40) != 0u ? 1 : 0) | ((TwoCam_labOn & TWOCAM_LAB_H9_ASGKEEP) != 0u ? 2 : 0));
        return false;
    }
    TwoCam_labOn = (TwoCam_labOn & TWOCAM_LAB_INKFREE) | ((p & 1) != 0 ? TWOCAM_LAB_H9_GATE40 : 0u) | ((p & 2) != 0 ? TWOCAM_LAB_H9_ASGKEEP : 0u);
    logInfo("m0btc: compose_twocam_h9 = %d: H9-3 gate40=%u%s H9-1 asgkeep=%u%s\n", p,
            (unsigned) ((TwoCam_labOn & TWOCAM_LAB_H9_GATE40) != 0u), m0bTcH9Note(TWOCAM_LAB_H9_GATE40),
            (unsigned) ((TwoCam_labOn & TWOCAM_LAB_H9_ASGKEEP) != 0u), m0bTcH9Note(TWOCAM_LAB_H9_ASGKEEP));
    return true;
}
// compose_twocam_h10 (lab only): the upright fine draw is on in a two-camera build (absent or
// 1); 0 turns it off, so a row's or a picture run's two arms are one package. A value but 0 or 1 is refused UNEXPECTED.
// Asked on where the build has no code for it (twocam.h TwoCam_h10Built 0), the line says "(compiled out)".
static M0B_TC_CODE bool m0bTcH10Set(int p) {
    if (p != 0 && p != 1) {
        logInfo("m0btc: UNEXPECTED compose_twocam_h10 = %d is not 0 or 1: refused (stays %d)\n", p, TwoCam_h10Off != 0u ? 0 : 1);
        return false;
    }
    TwoCam_h10Off = (uint8_t) (p == 0 ? 1u : 0u);
    logInfo("m0btc: compose_twocam_h10 = %d: H10-1 upright=%d%s\n", p, p, p == 1 && TwoCam_h10Built == 0u ? m0bTcCompiledOut : "");
    return true;
}
// compose_twocam_h11_off (an A/B key, lab only: m0b builds read it, a release has no reader and both
// levers on): 0 both on (every build's default), 1 the mixed seam copies off (z_seamcopy.c), 2 the turned sprites'
// in-view answer off (ctr_renderer.c's utflInView), 3 both off. Anything else is refused and logged UNEXPECTED.
static M0B_TC_CODE bool m0bTcH11Off(int p) {
    if (0 > p || p > 3) {
        logInfo("m0btc: UNEXPECTED compose_twocam_h11_off = %d is not 0..3: refused (stays %u)\n", p, (unsigned) TwoCam_h11Off);
        return false;
    }
    TwoCam_h11Off = (uint32_t) p;
    logInfo("m0btc: compose_twocam_h11_off = %d: mixed seam copies %s, turned in-view %s\n", p, (p & 1) ? "off" : "on",
            (p & 2) ? "off" : "on");
    return true;
}
// compose_twocam_inkfree (lab and -pt only: the release form has no reader and the
// draw path's test of it is the constant 0 there): 1 no camera is dual (twocam.h TWOCAM_LAB_INKFREE), so every draw
// takes its camera's put of unknown ink and no draw's ink is asked; 0, or the key absent, today's exact puts. A Split
// look question (a last bit at corners and under the projection's put), so it is a switch.
static M0B_CD_CODE bool m0bTcInkFreeSet(int p) {
    if (p != 0 && p != 1) {
        logInfo("m0btc: UNEXPECTED compose_twocam_inkfree = %d is not 0 or 1: refused (stays %d)\n", p,
                (TwoCam_labOn & TWOCAM_LAB_INKFREE) != 0u ? 1 : 0);
        return false;
    }
    TwoCam_labOn = (TwoCam_labOn & ~(uint32_t) TWOCAM_LAB_INKFREE) | (p == 1 ? (uint32_t) TWOCAM_LAB_INKFREE : 0u);
    logInfo("m0btc: compose_twocam_inkfree = %d: %s\n", p, p == 1 ? "no dual camera, no draw's ink asked" : "the exact puts");
    return true;
}
#ifndef CTRPORT_M0B_T1
// compose_twocam_cap (the lab and -pt forms: the release form reads no line and keeps the
// cap as built, 3). Both readers hand the line here, --ini's at the boot and settings.ini's when the battle split's
// setting is first asked, so the last line read is the one in force. A row needs no line to show its cap: each battle's
// camera report says the cap in force then (m0bTcCapSay), after every line was read; m0bTcSaid's line can come before
// a later cap line, so it never names the cap. The cap in force is twocamspec's own: its frame state's cap as tcsCameras
// reads it (3 until a line sets it, a line's value clamped to 3..TWOCAM_MAX), and 0 after a line of 0 (tcsOff: the
// specials off).
static struct { int32_t asked; uint8_t given; } m0bTcCapLine; // the last line's value, and whether a line was read
static M0B_CD_CODE void m0bTcCapSet(int p) {
    TwoCamSpec_cap(p);
    m0bTcCapLine.asked = p, m0bTcCapLine.given = 1;
}
static M0B_CD_CODE int32_t m0bTcCapNow(void) {
    uint32_t cap = TwoCamSpec_last()->cap;
    return m0bTcCapLine.given != 0 && m0bTcCapLine.asked == 0 ? 0 : cap >= 3 && cap <= TWOCAM_MAX ? (int32_t) cap : 3;
}
static M0B_CD_CODE void m0bTcCapSay(const M0bTc* t) {
    int32_t now = m0bTcCapNow();
    if (m0bTcCapLine.given == 0)
        logInfo("m0btc: room %d group %d: compose_twocam_cap in force %d (no compose_twocam_cap line: as built)\n", (int) t->room,
                (int) t->group, (int) now);
    else
        logInfo("m0btc: room %d group %d: compose_twocam_cap in force %d (the last compose_twocam_cap line: %d%s)\n", (int) t->room,
                (int) t->group, (int) now, (int) m0bTcCapLine.asked,
                now == 0 ? ", the specials off" : now != m0bTcCapLine.asked ? ", clamped" : "");
}
#endif
// (m0bTcOn, compose_twocam, is declared above CtrM0b_ini.) Whether this frame is the cameras' (the run and batch
// hooks ask it only with compose_twocam on).
static M0B_TC_CODE bool m0bTcIsLive(void) {
    return m0bTc != nullptr && m0bTc->live != 0;
}

// One draw as the camera entries see it: what the draw hook's site, the draw check's records and the backend's
// brackets are made from, each only when asked. The geometry is the call's own arguments, kept as the composer's
// entry (ctr_m0b.inc M0B_DRAW_X) would place them, and turned into ComposeOperands only when asked (m0bTcOperands).
// M0B_TC_INK: a lean hit numbered and counted whose set waits for the draw's ink (m0bTcLeanCommit, m0bTcInkWay).
enum { M0B_TC_NONE, M0B_TC_ONCE, M0B_TC_FULL, M0B_TC_PIECES, M0B_TC_INK };
// The geometry's kind (M0bTcDraw.kind), each the composer entry's PLACE: none; sprite (m0bSpriteBox, the quad test);
// part (m0bPartBox); rectangle (BS_BOX, m0bRuleRect's reach); box (BS_BOX of two corners, g 0-3); quad (bsQuadPlace
// of four points, g 0-7); points (bsPointsPlace of p0/p1, c0 points a stride c1, grown by x, y when `grow`); buffer
// (bsBufferPlace of p0 from c0, c1 vertices); the primitive's (Bs.prim); placed (r in g 0-3, x and y its corner:
// m0bTcSite places points, buffers and primitives once, as their entries take x and y from the place).
enum { M0B_TC_G_NONE, M0B_TC_G_SPRITE, M0B_TC_G_PART, M0B_TC_G_RECT, M0B_TC_G_BOX, M0B_TC_G_QUAD, M0B_TC_G_POINTS, M0B_TC_G_BUFFER,
       M0B_TC_G_PRIM, M0B_TC_G_PLACED };
typedef struct {
    Renderer* r;
    const Instance* inst; // a run's position: its drawable's instance (else the running one: vm->currentInstance)
    uint8_t call;         // COMPOSE_CALL_*
    uint8_t kind;         // M0B_TC_G_*
    uint8_t hasAlpha;     // the entry's call takes an alpha (a piece's alpha < 255 can be put in it)
    uint8_t once;         // the call can be made once only (a primitive's end)
    uint8_t bracket;      // the backend's brackets are open (endDraw at the end)
    uint8_t n, next;      // pieces, and the next one to ask
    uint8_t today;        // the composer's existing way, drawn by the cameras as they are (no records of its own)
    uint8_t bk;           // box, quad, points, buffer, primitive, placed: the bounds kind the entry tells the composer
    uint8_t grow;         // points: grown by (x, y) (a fan's centre)
    uint8_t drawMask;     // the cameras that drew it as the set (a plain answer), for its Bottom observation
    uint8_t inkNone;      // an answer whose resolver extends (REFLECT): the route without cameras gives it no ink
    uint8_t emitted;      // bit per piece emitted (PIECES)
    uint8_t copies;       // the entry draws a part's REFLECT copies (drawSpritePart, as the full entry's m0bPartCopies)
    uint8_t reflect;      // bit per q->piece: the piece's REFLECT copies are drawn after the call (m0bTcCopies)
    uint8_t excAsked;     // the excursion operand was read (m0bTcExcursion ran for this draw): excursion holds it
    uint8_t excursion;    // its value (Compose_excursionRead's active bit)
    uint8_t excFault;     // the read's motion fault (COMPOSE_MOTION_*), 0 none: the draw goes the full way
    uint8_t ahead, inkKept, landWant; // ahead: a run's ask (the spec counts nothing, the run credits), 2 Neon-X's (its landing kept in landWant, published when recorded)
    M0bLineEnds ends;     // a line's ends, as m0bDrawLine tells m0bExcBefore (the spear's check)
    M0bExc* excE;         // an own tracked draw: its Bottom overlap is observed after it is drawn (m0bTcExcAfter)
    float excBox[4];      // its tight ink (room units), as m0bExcBefore kept it
    int32_t tpag;
    float x, y, alpha;
    float near, far;      // box .. placed: what the ink reaches past the place (m0bRuleBounds' low and high)
    float g[8];           // sprite: ox, oy, xs, ys, angle; part: sx, sy, sw, sh, xs, ys, angle; rectangle: x2, y2, outline;
                          // text: its box's corners, then yscale, angle, separation (m0bTcInkOf's rows)
    const void* p0;       // points: xs (or the xy pairs); buffer: the VertexBuffer; text: the string
    const float* p1;      // points: ys; box: optional whole-sprite ox, oy, xs, ys, angle (the slow NX ask)
    int32_t c0, c1;
    CtrPlacePiece piece[TWOCAM_MAX];
    CtrPlaceMove move[TWOCAM_MAX];
} M0bTcDraw;
#if !defined(M0B_TC_EXCOPT_BOX)
#define M0B_TC_EXCOPT_BOX 1 // a lab form may define it to an expression of its own; 0 is the way before
#endif
// TC_EXC_OPT, appended (.text_tcexcship, the end of this file): the Draw's kept ink (m0bTcBoundsKeep, m0bTcQuickKept)
// and the Step's kept top (m0bTcGridTop), each the same call as the one it is made through.
#if M0B_TC_EXCOPT_BOX
static M0B_XS_CODE uint32_t m0bTcBoundsKeep(M0bTcDraw* q, float* b, bool* plain);
static M0B_XS_CODE bool m0bTcQuickKept(M0bTc* t, const M0bTcDraw* q, uint8_t mask, float* pc);
#define M0B_XS_BOUNDS m0bTcBoundsKeep
#define M0B_XS_QUICK m0bTcQuickKept
#else
#define M0B_XS_BOUNDS m0bTcBounds
#define M0B_XS_QUICK m0bTcQuickDraw
#endif
#if M0B_TC_EXCOPT_TOP
static M0B_XS_CODE uint32_t m0bTcGridTop(float* r, Renderer* renderer, const TexturePageItem* t, float x, float y, float originX,
                                         float originY, float xscale, float yscale, float angleDeg, const float* grid);
#define M0B_XS_GRIDTOP m0bTcGridTop
#else
#define M0B_XS_GRIDTOP m0bSpriteGridBox
#endif
// starlever (.text_starlever, the end of this file): the pieces' record takes the ink its draw's ask
// made (m0bTcDrawInk), the same call as the one it is made through.
#ifndef M0B_SL_CODE
#define M0B_SL_CODE __attribute__((noinline, noclone, section(".text_starlever")))
#endif
static M0B_SL_CODE uint32_t m0bTcDrawInk(const M0bTcDraw* q, float* pc);
#ifdef CTRPORT_ASG_ROLL // (asgember, this file's end: Split G100's embers, in front of the camera sprite entry)
bool CtrAsgEmber_sprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang, uint32_t color,
                        float alpha);
uint32_t CtrDrawpath_twocamCustomCause(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b);
void CtrAsgEmber_report(void);
// Two references whose targets are asgember's (same size, the rest of this file as it was): the camera sprite slot and
// both identity checks name the slot's entry, a static of this file (an entry in another file reorders this file's
// camera code, as m0bTcDrawSprite then has no taken address); the report's first count clear after its epoch lines is
// source/z_asgembertc.c's, which says the battle's ember total and restarts its counts, then clears. The retain
// fallback keeps the stock entry: only a declared retain row (none in Asgore's declaration) reaches it.
static void CtrAsgEmber_drawSprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang,
                                   uint32_t color, float alpha);
void* CtrAsgEmber_countsClear(void* counts, int c, size_t n);
#define M0B_TC_SPRITE_ENTRY CtrAsgEmber_drawSprite
#define M0B_TC_COUNTS_CLEAR CtrAsgEmber_countsClear
#else
#define M0B_TC_SPRITE_ENTRY m0bTcDrawSprite
#define M0B_TC_COUNTS_CLEAR memset
#endif
#define M0B_TC_Q(renderer, call_, tpag_, x_, y_, alpha_, has_) \
    { .r = (renderer), .inst = nullptr, .call = (uint8_t) (call_), .hasAlpha = (has_), .tpag = (tpag_), .x = (x_), .y = (y_), .alpha = (alpha_) }
// The geometry of an entry whose place is a box of two corners, or four points, with its bounds kind and reach.
#define M0B_TC_BOX(q, bk_, near_, far_, x1, y1, x2, y2) \
    ((q).kind = M0B_TC_G_BOX, (q).bk = (uint8_t) (bk_), (q).near = (near_), (q).far = (far_), (q).g[0] = (x1), (q).g[1] = (y1), (q).g[2] = (x2), (q).g[3] = (y2))
#define M0B_TC_QUAD(q, near_, far_, x1, y1, x2, y2, x3, y3, x4, y4)                                                              \
    ((q).kind = M0B_TC_G_QUAD, (q).bk = COMPOSE_BOUNDS_ACTUAL, (q).near = (near_), (q).far = (far_), (q).g[0] = (x1), (q).g[1] = (y1), \
     (q).g[2] = (x2), (q).g[3] = (y2), (q).g[4] = (x3), (q).g[5] = (y3), (q).g[6] = (x4), (q).g[7] = (y4))
// H19 EXC_LEAN's draws (m0bTcLeanExc; each is one of m0btc-h4's miss=, the ordinary tables' miss): taken, of them
// observed on the Bottom, and those asked the whole way by what was not proved, every one (m0bTcReport's call). Placed
// before the file's first T1 line (m0bTcSay) so that its kinds string takes the object's next counter (GCC numbers these
// locals in reverse definition order) and no camera constant is renamed; its code is the one it had in m0bTcReport.
static __attribute__((noinline, section(".text_exclean"))) void m0bTcExcSay(const M0bTc* t, const M0bTcCount* c) {
    const uint32_t* x = c->exc;
    if ((x[M0B_TC_EXC_TAKEN] | x[M0B_TC_EXC_STATE] | x[M0B_TC_EXC_SAMPLE] | x[M0B_TC_EXC_MASK] | x[M0B_TC_EXC_UNLANDED] |
         x[M0B_TC_EXC_QUICK] | x[M0B_TC_EXC_STAY] | x[M0B_TC_EXC_MARGIN] | x[M0B_TC_EXC_EDGE] | x[M0B_TC_EXC_BOTTOM] | x[M0B_TC_EXC_FELL]) != 0)
        logInfo("m0btc-exc: room %d group %d: excursion rule draws taken %u (observed on the Bottom %u); asked the whole way: state %u, "
                "sample %u, no mask %u, unlanded %u, quick %u, stay %u, margin %u, edge %u, bottom %u; set refused %u\n",
                (int) t->room, (int) t->group, (unsigned) x[M0B_TC_EXC_TAKEN], (unsigned) x[M0B_TC_EXC_OBSERVED],
                (unsigned) x[M0B_TC_EXC_STATE], (unsigned) x[M0B_TC_EXC_SAMPLE], (unsigned) x[M0B_TC_EXC_MASK],
                (unsigned) x[M0B_TC_EXC_UNLANDED], (unsigned) x[M0B_TC_EXC_QUICK], (unsigned) x[M0B_TC_EXC_STAY],
                (unsigned) x[M0B_TC_EXC_MARGIN], (unsigned) x[M0B_TC_EXC_EDGE], (unsigned) x[M0B_TC_EXC_BOTTOM],
                (unsigned) x[M0B_TC_EXC_FELL]);
}
static M0B_TC_CODE void m0bTcSay(M0bTc* t, uint32_t fall, uint32_t why) {
    if (t != nullptr ? t->said[fall] >= 4u : !m0bTcNoStateSays(why)) return; // (no state: why is the battle's count)
    if (t != nullptr) t->said[fall]++;
    const M0b* m = m0bState;
    logInfo("m0btc: room %d group %d frame %u: fall %u, %s (%u), class %s: the frame goes the composer's per-draw route (game frame %d; M0B_TWOCAM_FALL)\n",
            m != nullptr ? (int) m->battle.room : -1, m != nullptr ? (int) m->battle.group : -1, m != nullptr ? (unsigned) m->epoch : 0u,
            (unsigned) fall, m0bTcFallNames[fall], (unsigned) why, m0bTcFallClass[fall], (int) m0bGameFrame());
}

// The call's place r (room units; r[0] > r[2]: none) and the bounds kind its entry tells the composer, with what its
// ink reaches past it (low, high): the composer entry's PLACE and BOUNDS, call by call (ctr_m0b.inc M0B_DRAW_X sites).
static M0B_TC_CODE uint32_t m0bTcPlace(const M0bTcDraw* q, float* r, float* low, float* high) {
    *low = *high = 0.0f;
    switch (q->kind) {
    case M0B_TC_G_SPRITE: return m0bBoxKindOf(m0bSpriteBox(r, q->r, q->tpag, q->x, q->y, q->g[0], q->g[1], q->g[2], q->g[3], q->g[4], q->alpha));
    case M0B_TC_G_PART:
        return m0bBoxKindOf(m0bPartBox(r, q->r, q->tpag, q->g[0], q->g[1], q->g[2], q->g[3], q->x, q->y, q->g[4], q->g[5], q->g[6], q->alpha));
    case M0B_TC_G_RECT: (void) m0bRuleRect(q->g[2] != 0.0f, low, high); bsBox(r, q->x, q->y, q->g[0], q->g[1]); return COMPOSE_BOUNDS_ACTUAL;
    case M0B_TC_G_BOX: bsBox(r, q->g[0], q->g[1], q->g[2], q->g[3]); break;
    case M0B_TC_G_QUAD: bsQuadPlace(r, q->g[0], q->g[1], q->g[2], q->g[3], q->g[4], q->g[5], q->g[6], q->g[7]); break;
    case M0B_TC_G_POINTS:
        bsPointsPlace(r, (const float*) q->p0, q->p1, q->c0, q->c1);
        if (q->grow) bsGrow(r, q->x, q->y);
        break;
    case M0B_TC_G_BUFFER: bsBufferPlace(r, (const VertexBuffer*) q->p0, q->c0, q->c1); break;
    case M0B_TC_G_PRIM: memcpy(r, bsState.bs->prim, 4 * sizeof(float)); break;
    case M0B_TC_G_PLACED: memcpy(r, q->g, 4 * sizeof(float)); break;
    default: return COMPOSE_BOUNDS_UNKNOWN;
    }
    *low = q->near, *high = q->far;
    return q->bk;
}

// The draw's tight bounds in room units and their kind (m0bRuleBounds over the place), and whether the world matrix
// is plain.
static M0B_TC_CODE uint32_t m0bTcBounds(const M0bTcDraw* q, float* b, bool* plain) {
    float r[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    float low, high;
    uint32_t kind = m0bTcPlace(q, r, &low, &high);
    const float* w = q->r->gmlMatrices[MATRIX_WORLD].m;
    *plain = w[0] == 1.0f && w[1] == 0.0f && w[4] == 0.0f && w[5] == 1.0f && w[12] == 0.0f && w[13] == 0.0f;
    return m0bRuleBounds(kind, r, *plain, low, high, b);
}

// A whole sprite's quad test (m0bQuad): the frame's box, ACTUAL, *quad 1; else b and kind as they are.
static M0B_TC_CODE uint32_t m0bTcQuad(const M0bTcDraw* q, bool plain, float* b, uint32_t kind, uint8_t* quad) {
    *quad = 0;
    const M0b* m = m0bState;
    const float* g = q->kind == M0B_TC_G_SPRITE ? q->g : q->kind == M0B_TC_G_BOX ? q->p1 : nullptr;
    if (g != nullptr && m != nullptr && !m0bRuleQuadFar(q->x, q->y, g[0], g[1], g[2], g[3], g[4], m->view)) {
        const M0bSprite spr = { q->tpag, g[0], g[1], g[2], g[3], g[4], 0u, q->alpha, 1 };
        float frameBox[4];
        if (m0bQuad(m, q->r, &spr, q->x, q->y, plain, m->view, frameBox) != 0) {
            *quad = 1;
            memcpy(b, frameBox, sizeof(frameBox));
            kind = COMPOSE_BOUNDS_ACTUAL;
        }
    }
    return kind;
}

static M0B_TC_CODE const Instance* m0bTcInst(const M0bTcDraw* q) {
    if (q->inst != nullptr) return q->inst;
    const Runner* runner = q->r->runner;
    return runner != nullptr && runner->vmContext != nullptr ? runner->vmContext->currentInstance : nullptr;
}

// The excursion operand of a tracked site's own draw, as m0bBefore gives it (m0bExcBefore, from the call's tight ink,
// before the quad's frame box can widen it), read once a draw. op: the tight bounds and kind, instY. A motion fault
// leaves op->excursion 0 and q->excFault set: the draw then goes the full way (m0bTcAnswer), as m0bBefore sends a
// faulted draw the existing way, and the full entry takes this read (m0bTcExcTake) rather than reading again. An own
// draw keeps its record for its Bottom observation (m0bTcExcAfter).
static M0B_TC_CODE void m0bTcExcursion(M0bTcDraw* q, const Instance* inst, uint32_t object, ComposeOperands* op) {
    M0b* m = m0bState;
    if (q->excAsked) {
        op->excursion = q->excursion;
        return;
    }
    q->excAsked = 1;
    if (m == nullptr || !m->excOn || m0bLingerNow != nullptr || inst == nullptr || COMPOSE_MAX_OBJECTS <= object ||
        (m->excTracked[object / 32u] >> (object % 32u) & 1u) == 0)
        return;
    int32_t asset = m0bSpriteOf(m, q->tpag);
    bool ownSprite = asset >= 0 && asset == inst->spriteIndex;
    const float* checkTop = &op->bounds[1];
    float gridBox[4];
    if (m0bMode == M0B_PLACED && ownSprite && q->kind == M0B_TC_G_SPRITE && op->boundsKind == COMPOSE_BOUNDS_ACTUAL) {
        // (m0bBefore's spr.whole == 1: the drawSprite entry's, as M0B_TC_G_SPRITE is)
        const DataWin* dw = q->r->dataWin;
        checkTop = nullptr;
        if (dw != nullptr && (uint32_t) q->tpag < dw->tpag.count &&
            M0B_XS_GRIDTOP(gridBox, q->r, &dw->tpag.items[q->tpag], q->x, q->y, q->g[0], q->g[1], q->g[2], q->g[3], q->g[4],
                             m->excGrid) == COMPOSE_BOUNDS_ACTUAL)
            checkTop = &gridBox[1];
    }
    M0bDraw* d = &m0bTc->exc;
    d->excFault = 0;
    d->exc = nullptr;
    m0bExcBefore(m, inst, q->call, object, op, ownSprite, checkTop, q->ends, q->r->runner->viewCurrent != 0, d);
    q->excursion = op->excursion;
    q->excFault = d->excFault;
    q->excE = d->exc;
    if (d->exc != nullptr) memcpy(q->excBox, d->excBox, sizeof(q->excBox));
}

// A draw the cameras send the full way after its excursion was read: its full entry's m0bBefore takes the read
// (operand, fault, own record) instead of reading the Step's sample again (m0bExcBefore's note and marks are once a
// draw). Set by M0B_TC_GO around the full call alone.
static M0bTcDraw* m0bTcExcHand M0B_TC_BSS;
static M0B_TC_CODE bool m0bTcExcTake(ComposeOperands* op, M0bDraw* d) {
    M0bTcDraw* q = m0bTcExcHand;
    if (q == nullptr || !q->excAsked) return false;
    m0bTcExcHand = nullptr;
    op->excursion = q->excursion;
    d->excFault = q->excFault;
    d->exc = q->excE;
    if (q->excE != nullptr) memcpy(d->excBox, q->excBox, sizeof(d->excBox));
    q->excE = nullptr;
    return true;
}

// A line entry's ends for a LINE site's sample (m0bDrawLine's m0bLine; spear: Undying's spear's endpoints).
static M0B_TC_CODE M0bLineEnds m0bTcLineEnds(const Renderer* r, float x1, float y1, float x2, float y2, float width, bool spear) {
    M0bLineEnds ends = { y1, y2, M0B_LINE_PRESENT };
    const M0b* m = m0bState;
    if (!spear || m == nullptr || !m->excOn || width != 1.0f) return ends;
    const Runner* runner = r->runner;
    const Instance* inst = runner->vmContext->currentInstance;
    uint32_t object = inst != nullptr ? (uint32_t) inst->objectIndex : COMPOSE_MAX_OBJECTS;
    if (object < COMPOSE_MAX_OBJECTS && (m->excTracked[object / 32u] >> (object % 32u) & 1u) != 0) {
        const M0bExc* e = m0bExcFind((M0b*) m, inst, COMPOSE_MOTION_INSTANCE, false);
        if (e != nullptr && e->self == M0B_SELF_SPEAR && m0bSpearLineMatches(e, runner->applyOffsetForPrimitives ? 1.0f : 0.0f, x1, y1, x2, y2))
            ends.set = M0B_LINE_SPEAR;
    }
    return ends;
}

// The draw hook's site (TwoCamDrawSite) and its three asks. The operands are m0bBefore's, field for field: the
// tight bounds, a tracked site's excursion (m0bTcExcursion), then the quad test.
static M0B_TC_CODE bool m0bTcOperands(const TwoCamDrawSite* site, ComposeOperands* out) {
    M0bTcDraw* q = (M0bTcDraw*) site->ctx;
    if (q->kind == M0B_TC_G_NONE) return false;
    float b[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool plain;
    uint32_t kind = M0B_XS_BOUNDS(q, b, &plain);
    const Instance* inst = (const Instance*) site->instance;
    bool known = inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex;
    memset(out, 0, sizeof *out);
    out->instY = known ? (float) inst->y : 0.0f;
    out->x = q->x;
    out->y = q->y;
    memcpy(out->bounds, b, sizeof(out->bounds));
    out->boundsKind = (uint8_t) kind;
    m0bTcExcursion(q, known ? inst : nullptr, site->site.object, out);
    out->boundsKind = (uint8_t) m0bTcQuad(q, plain, out->bounds, out->boundsKind, &out->quad);
    out->landed = known && CtrM0b_landed(inst) ? 1 : 0; m0bEntryOperands(&m0bState->frame, known ? inst : nullptr, out);
    return true;
}
static M0B_TC_CODE uint8_t m0bTcLanded(const TwoCamDrawSite* site) {
    const Instance* inst = (const Instance*) site->instance;
    return inst != nullptr && CtrM0b_landed(inst) ? 1u : 0u;
}
static M0B_TC_CODE void m0bTcLand(const TwoCamDrawSite* site) { M0bTcDraw* q = (M0bTcDraw*) site->ctx; // (Neon-X's ask: wanted, not yet published)
    Instance* inst = (Instance*) site->instance; if (q->ahead == 2) { q->landWant = 1; return; }
    M0b* m = m0bState;
    if (inst == nullptr || CtrM0b_landed(inst)) return;
    CtrM0b_land(inst);
    if (m != nullptr) m->landed++;
}
static M0B_TC_CODE void m0bTcSite(void* ctx, TwoCamDrawSite* s) {
    M0bTcDraw* q = (M0bTcDraw*) ctx;
    if (q->kind == M0B_TC_G_POINTS || q->kind == M0B_TC_G_BUFFER || q->kind == M0B_TC_G_PRIM) {
        // Their entries give the composer the place's corner as x, y (M0B_DRAW_X's PX, PY): placed once, here.
        float r[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
        float low, high;
        q->bk = (uint8_t) m0bTcPlace(q, r, &low, &high);
        memcpy(q->g, r, sizeof(r));
        if (q->kind != M0B_TC_G_POINTS || !q->grow) q->x = r[0], q->y = r[1];
        q->kind = M0B_TC_G_PLACED;
    }
    M0b* m = m0bState;
    const Runner* runner = q->r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = m0bTcInst(q);
    bool known = vm != nullptr && inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex;
    s->site.object = known ? m0bDrawnAs(m, vm, inst) : COMPOSE_NO_OBJECT;
    int32_t sub = vm != nullptr ? vm->currentEventSubtype : 0;
    s->site.event = vm == nullptr || vm->currentEventType != EVENT_DRAW ? COMPOSE_EVENT_OTHER
                    : (sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW);
    s->site.call = q->call;
    s->site.asset = m0bSpriteOf(m, q->tpag); // (the composer's m0bSpr.tpag: every entry that has an item sets it, -1 else)
    if (m0bTc != nullptr) m0bTc->lastSite = s->site;
    s->instance = inst;
    s->tpag = q->tpag;
    s->x = q->x;
    s->y = q->y;
    s->ctx = q;
    s->operands = m0bTcOperands;
    s->landed = m0bTcLanded;
    s->land = m0bTcLand;
    s->ahead = q->ahead;
}

// The ink the route without cameras gives a draw (its CtrPlaceDraw.ink and .bounds in PC pixels, which dpWhereAt
// reads): the call's box when it is ACTUAL (m0bRuleBounds over the place, before the quad's frame box: the full
// entry's inkBox, m0bFastDrawOf's op box), divided as m0bPlaceWay divides it; else a text's rows under a plain world
// (m0bTextRows, 2 | 8); else none. None too under an answer whose resolver extends (m0bPlaceWay's d->ink = 0).
static M0B_TC_CODE uint32_t m0bTcInkOf(const M0bTcDraw* q, float* pc) {
    const M0b* m = m0bState;
    if (m == nullptr || q->inkNone != 0 || q->reflect != 0) return 0;
    const ComposeFrame* f = &m->frame;
    float b[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool plain;
    if (m0bTcBounds(q, b, &plain) == COMPOSE_BOUNDS_ACTUAL) {
        pc[0] = (b[0] - f->viewX) / f->cx;
        pc[1] = (b[1] - f->viewY) / f->cy;
        pc[2] = (b[2] - f->viewX) / f->cx;
        pc[3] = (b[3] - f->viewY) / f->cy;
        return 15;
    }
    if (q->call == COMPOSE_CALL_TEXT && plain && q->p0 != nullptr) {
        const M0bText txt = { (const char*) q->p0, q->g[4], q->g[5], q->g[6] };
        float top = 0.0f, bottom = 0.0f;
        if (m0bTextRows(q->r, &txt, q->y, 2.0f * f->cy, &top, &bottom)) {
            pc[1] = (top - f->viewY) / f->cy;
            pc[3] = (bottom - f->viewY) / f->cy;
            return 2 | 8;
        }
    }
    return 0;
}

// The draw's context for the backend's brackets and the draw check (CtrPlaceDraw): its number, instance, object,
// call, the PC pixels its ink is known to stay in (m0bTcInkOf), its alpha as makeColor rounds it.
static M0B_TC_CODE void m0bTcDrawOf(const M0bTc* t, const M0bTcDraw* q, CtrPlaceDraw* c) {
    const Instance* inst = m0bTcInst(q);
    memset(c, 0, sizeof *c);
    c->sequence = t->seq - 1u; // (m0bTcOpen numbered it)
    c->instance = inst != nullptr ? (uint32_t) inst->instanceId : 0u;
    c->object = inst != nullptr && inst->objectIndex >= 0 ? (uint16_t) inst->objectIndex : 0xFFFFu;
    c->call = q->call;
    c->pieces = q->n;
    c->once = q->once;
    float a = q->alpha > 1.0f ? 1.0f : q->alpha;
    c->alpha = !q->hasAlpha ? 255u : !(a > 0.0f) ? 0u : (uint8_t) (a * 255.0f + 0.5f);
    c->ink = (uint8_t) m0bTcDrawInk(q, c->bounds);
    if (q->reflect != 0) c->extend = COMPOSE_EXTEND_REFLECT; // (the copies: no CTR_PLACE_DONE, bounds bound nothing)
    c->list = q->piece;
}

// The frame's dual cameras (CtrDrawpath_twocamDual), asked once the draw path has built the frame's puts: 0 while it
// cannot (its set refuses then too).
static inline __attribute__((always_inline)) uint8_t m0bTcDual(M0bTc* t, Renderer* r) {
    if (__builtin_expect(t->dual < 0, 0)) {
        int32_t d = CtrDrawpath_twocamDual(r);
        if (d < 0) return 0;
        t->dual = (int16_t) d;
    }
    return (uint8_t) t->dual;
}
// No box: every side of it passes every view's edge the way ink inside does (a set's dual cameras, CustomIn).
static const float m0bTcNever[4] M0B_TC_RO = { 1.0e30f, 1.0e30f, -1.0e30f, -1.0e30f };
// A quick box at a view's edge. pc is an upright draw's quick box, which holds DrawPC's box, and
// the box of its sides moved in by both margins (CtrDrawpath_twocamQuickInner) is held by DrawPC's box. The set's test
// (dpOutOf) asks of each side only whether it stays on the view's side of an edge, so a camera that holds pc holds
// DrawPC's box, and one that does not hold the inner box does not hold DrawPC's. True when the inner box is in the
// same dual cameras as pc (`in`): then DrawPC's box is in exactly those, and pc puts the draw as DrawPC's box would.
static M0B_CD_CODE bool m0bTcQuickEdge(Renderer* r, uint8_t mask, const TwoCamCamera* cams, uint32_t n, const float* pc, uint8_t in) {
    float inner[4];
    CtrDrawpath_twocamQuickInner(r, pc, inner);
    return (cams != nullptr ? CtrDrawpath_twocamCustomIn(r, cams, n, 15, inner) : CtrDrawpath_twocamIn(r, mask, 15, inner)) == in;
}
// What a quick ask (`why`, its box pc; `upright`: the draw is not turned, so pc is its corners' box and not a circle's)
// comes to under a set whose dual cameras are those of `mask` (cams null: the frame's) or of the custom set cams, n:
// true when pc puts the draw in each dual camera as DrawPC's box would have it put (ink 15, pc): pc lies in every
// dual camera's moved view (the set's own test, dpWhereAt's), so DrawPC's box, which it holds, does too; or pc is at
// a view's edge and settles it all the same (m0bTcQuickEdge). False: DrawPC is to be asked; what the quick ask came to
// is counted either way. Inlined in its two callers (a call of eight arguments an ask cost 40 instructions).
static inline __attribute__((always_inline)) bool m0bTcQuickSettle(M0bTc* t, Renderer* r, uint32_t why, bool upright, uint8_t mask,
                                                                  const TwoCamCamera* cams, uint32_t n, const float* pc) {
    if (why == CTR_TCQ_TAKEN) {
        uint8_t all = cams != nullptr ? CtrDrawpath_twocamCustomIn(r, cams, n, 15, m0bTcNever) : (uint8_t) (m0bTcDual(t, r) & mask);
        uint8_t in = cams != nullptr ? CtrDrawpath_twocamCustomIn(r, cams, n, 15, pc) : CtrDrawpath_twocamIn(r, mask, 15, pc);
        bool settled = in == all || (upright && m0bTcQuickEdge(r, mask, cams, n, pc, in));
        if (!settled || all == 0) why = CTR_TCQ_EDGE;
        else m0bPendLast = 0; // (as m0bSpriteBox leaves it for a box DrawPC gives, ctr_m0b.inc:1836)
    }
    t->n.quick[why]++;
    return why == CTR_TCQ_TAKEN;
}
// The put fix's quick ink (diag/ctr_twocam_quick.h) of a whole sprite draw under such a set (m0bTcQuickSettle of its
// quick box). Its caller has checked what m0bTcInkOf and m0bTcPosInk check before DrawPC.
static M0B_TC_CODE bool m0bTcQuickIn(M0bTc* t, Renderer* r, int32_t tpag, float x, float y, const float* f, float alpha, uint8_t mask,
                                     const TwoCamCamera* cams, uint32_t n, float* pc) {
    uint32_t why = CtrDrawpath_twocamQuickTight(r, tpag, x, y, f, alpha, pc, t->qmemo);
    return m0bTcQuickSettle(t, r, why, f[4] == 0.0f, mask, cams, n, pc);
}
// The quick ink of an upright part draw, as m0bTcQuickIn's for the frame's cameras of `mask`:
// g the part and its scale as M0bTcDraw keeps them (sx, sy, sw, sh, xs, ys).
static M0B_CD_CODE bool m0bTcQuickPart(M0bTc* t, Renderer* r, int32_t tpag, float x, float y, const float* g, float alpha, uint8_t mask, float* pc) {
    float p5[5] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    uint32_t why = CtrDrawpath_twocamQuickPart(r, tpag, g, x, y, g[4], g[5], alpha, p5);
    memcpy(pc, p5, 4 * sizeof(float));
    return m0bTcQuickSettle(t, r, why, true, mask, nullptr, 0, pc);
}
// The quick ink of draw q (m0bTcInkOf's draw): a placed whole sprite, or an upright part, under a plain world whose ink
// m0bTcInkOf would ask DrawPC for; any other draw is NOTSPRITE.
static M0B_TC_CODE bool m0bTcQuickDraw(M0bTc* t, const M0bTcDraw* q, uint8_t mask, float* pc) {
    const M0b* m = m0bState;
    const float* w = q->r->gmlMatrices[MATRIX_WORLD].m;
    bool part = q->kind == M0B_TC_G_PART && q->g[6] == 0.0f;
    if (m == nullptr || q->inkNone != 0 || q->reflect != 0 || (q->kind != M0B_TC_G_SPRITE && !part) || !m->composed || m0bMode != M0B_PLACED ||
        !(w[0] == 1.0f && w[1] == 0.0f && w[4] == 0.0f && w[5] == 1.0f && w[12] == 0.0f && w[13] == 0.0f)) {
        t->n.quick[CTR_TCQ_NOTSPRITE]++;
        return false;
    }
    if (part) return m0bTcQuickPart(t, q->r, q->tpag, q->x, q->y, q->g, q->alpha, mask, pc);
    return m0bTcQuickIn(t, q->r, q->tpag, q->x, q->y, q->g, q->alpha, mask, nullptr, 0, pc);
}
// The cameras in `mask` for draw q, each dual one put by q's ink as the route without cameras puts q's piece
// (CtrDrawpath_twocamUseInk): the quick ink where it settles the put, else m0bTcInkOf's (DrawPC's). m0bTcUseQ asks
// the ink only where the mask has a dual camera.
static M0B_TC_CODE bool m0bTcUseInk(M0bTc* t, M0bTcDraw* q, uint8_t mask) {
    float pc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    t->n.inkDraws++;
    if (M0B_TC_QUICK && M0B_XS_QUICK(t, q, mask, pc)) return CtrDrawpath_twocamUseInk(q->r, mask, 15, pc);
    t->n.inkBoxes++;
    return CtrDrawpath_twocamUseInk(q->r, mask, m0bTcInkOf(q, pc), pc);
}
static inline __attribute__((always_inline)) bool m0bTcUseQ(M0bTc* t, M0bTcDraw* q, uint8_t mask) {
    if (__builtin_expect((m0bTcDual(t, q->r) & mask) == 0, 1)) return CtrDrawpath_twocamUse(q->r, mask);
    return m0bTcUseInk(t, q, mask);
}

// Camera i as a piece of a draw: the camera's panel, move and clip, or the answer's for this draw (moved, clipped),
// and the answer's alpha (CTR_PLACE_ALPHA_CALL when under 255). m is the effective transform: 1, 0, 0, 1, dx, dy.
static M0B_TC_CODE void m0bTcPiece(const TwoCamPair* pair, const TwoCamDrawAnswer* a, uint32_t i, CtrPlacePiece* p, CtrPlaceMove* mv) {
    const TwoCamCamera* c = &pair->cam[i];
    bool moved = a != nullptr && (a->moved >> i & 1u) != 0, clipped = a != nullptr && (a->clipped >> i & 1u) != 0;
    uint8_t panel = moved ? a->panel[i] : c->panel;
    int32_t dx = moved ? a->dx[i] : c->dx, dy = moved ? a->dy[i] : c->dy;
    const int16_t* clip = clipped ? a->clip[i] : c->clip;
    memset(p, 0, sizeof *p);
    p->panel = panel == TWOCAM_PANEL_BOTTOM ? CTR_PLACE_BOTTOM : CTR_PLACE_TOP;
    p->op = CTR_PLACE_TRANSLATE;
    p->alpha = a != nullptr ? a->alpha[i] : 255u;
    p->flags = (uint8_t) (CTR_PLACE_MUST_CLIP | (p->alpha < 255u ? CTR_PLACE_ALPHA_CALL : 0));
    p->key[0] = CTR_PLACE_MOVE_NO_KEY;
    memcpy(p->clip, clip, sizeof(p->clip));
    p->m[0] = 1.0f, p->m[3] = 1.0f, p->m[4] = (float) dx, p->m[5] = (float) dy;
    p->fillItem = -1;
    memset(mv, 0, sizeof *mv);
    mv->panel = p->panel;
    mv->op = CTR_PLACE_TRANSLATE;
    mv->flags = CTR_PLACE_MOVE_UNCULLED | CTR_PLACE_MOVE_DYNAMIC;
    mv->placement = CTR_PLACE_MOVE_NO_KEY;
    mv->alpha = 255;
    mv->dx = (float) dx, mv->dy = (float) dy;
    memcpy(mv->clip, clip, sizeof(mv->clip));
}

// The cameras of `mask` as the draw's pieces (the draw check's records of a camera draw; an own tracked draw's
// Bottom observation).
static M0B_TC_CODE uint32_t m0bTcCameraPieces(const M0bTc* t, uint8_t mask, M0bTcDraw* q) {
    uint32_t n = 0;
    for (uint32_t i = 0; t->pair.count > i; i++) {
        if ((mask >> i & 1u) == 0 || !t->pair.cam[i].on) continue;
        m0bTcPiece(&t->pair, nullptr, i, &q->piece[n], &q->move[n]);
        n++;
    }
    return n;
}

// ---[ A part's REFLECT copies through the cameras (Asriel's rounded edge) ]---
// The full entry draws a sprite part under REFLECT piece by piece: the call's own part, then the copies that piece
// shows above and below the PC view (m0bPartCopies, m0bRuleExtendPart). The cameras draw it the same way, each
// drawing camera (its place, or the answer's when moved or clipped) being a piece. Only drawSpritePart has copies:
// under REFLECT every other call is its own geometry, as in the full entry.
static M0B_TC_CODE uint32_t m0bTcCopiesOf(const M0bTcDraw* q, const CtrPlacePiece* p, ComposePiece* c, ComposeExtendPart* out) {
    memset(c, 0, sizeof *c);
    c->panel = p->panel == CTR_PLACE_BOTTOM ? COMPOSE_PANEL_BOTTOM : COMPOSE_PANEL_TOP;
    c->op = COMPOSE_OP_TRANSLATE;
    c->alpha = p->alpha;
    c->dx = p->m[4], c->dy = p->m[5];
    c->clipRect.x0 = p->clip[0], c->clipRect.y0 = p->clip[1], c->clipRect.x1 = p->clip[2], c->clipRect.y1 = p->clip[3];
    const ComposeFrame* f = &m0bState->frame;
    const ComposeExtendPart part = { q->g[0], q->g[1], q->g[2], q->g[3], q->x, q->y, q->g[4], q->g[5] };
    return m0bRuleExtendPart(COMPOSE_EXTEND_REFLECT, q->g[6], &part, c, f->viewY, f->cy, out);
}

// Piece k's copies (q->piece[k]), drawn through what places the draw now: the piece's bracket, or the set.
static M0B_TC_CODE void m0bTcCopies(M0bTcDraw* q, uint32_t k, uint32_t color, float alpha) {
    ComposePiece c[TWOCAM_MAX];
    ComposeExtendPart copy[COMPOSE_EXTEND_REFLECT_MAX];
    uint32_t n = m0bTcCopiesOf(q, &q->piece[k], &c[k], copy);
#if defined(CTRPORT_DRAWCHECK)
    ComposeExtendPart other[COMPOSE_EXTEND_REFLECT_MAX];
    for (uint32_t i = 0; q->n > i; i++) {
        if (i != k) m0bTcCopiesOf(q, &q->piece[i], &c[i], other);
    }
    const float given[9] = { q->g[0], q->g[1], q->g[2], q->g[3], q->x, q->y, q->g[4], q->g[5], q->g[6] };
    const ComposeFrame* f = &m0bState->frame;
    M0B_DC_EXTEND(COMPOSE_EXTEND_REFLECT, k, c, q->n, f->viewY, f->cy, given, 9u, n != 0 ? &copy[0].sx : nullptr, 8u * n);
#endif
    for (uint32_t i = 0; n > i; i++) {
        const ComposeExtendPart* e = &copy[i];
        BS_IN->drawSpritePart(q->r, q->tpag, e->sx, e->sy, e->sw, e->sh, e->x, e->y, e->xs, e->ys, 0.0f, 0.0f, 0.0f, color, alpha);
    }
}

// A REFLECT answer drawn as the set (the pair's own cameras of `mask`, as they are, in q->piece): true when its
// copies can be drawn once through the set after the call, q->reflect then the one piece that shows copies (or none).
// A copy is only on rows outside the PC view, in the copies' reach, that its piece shows: through a camera that shows
// no such row (it would make no copy of its own) it is nothing. So the set is exact when one camera at most shows
// copies, it is one the answer extends, and no other camera of the set draws on its panel where it does (the full
// entry draws a piece's part and copies before the next piece's part). Else false: the draw is pieces.
static M0B_TC_CODE bool m0bTcCopiesOnce(const M0bTc* t, M0bTcDraw* q, uint8_t mask, uint8_t reflect) {
    ComposePiece c;
    ComposeExtendPart copy[COMPOSE_EXTEND_REFLECT_MAX];
    uint32_t n = 0, shown = 0;
    int32_t k = -1;
    for (uint32_t i = 0; t->pair.count > i; i++) {
        if ((mask >> i & 1u) == 0 || !t->pair.cam[i].on) continue;
        m0bTcPiece(&t->pair, nullptr, i, &q->piece[n], &q->move[n]);
        if (m0bTcCopiesOf(q, &q->piece[n], &c, copy) != 0) {
            shown++;
            if ((reflect >> i & 1u) != 0) k = (int32_t) n;
        }
        n++;
    }
    q->n = (uint8_t) n;
    q->reflect = 0;
    if (shown == 0) return true;
    if (shown > 1 || k < 0) return false;
    const CtrPlacePiece* p = &q->piece[k];
    for (uint32_t j = 0; n > j; j++) {
        const CtrPlacePiece* o = &q->piece[j];
        if ((int32_t) j != k && o->panel == p->panel && o->clip[0] < p->clip[2] && p->clip[0] < o->clip[2] && o->clip[1] < p->clip[3] &&
            p->clip[1] < o->clip[3])
            return false;
    }
    q->reflect = (uint8_t) (1u << k);
    return true;
}

// An own tracked draw the cameras drew (q->excE): its Bottom overlap, observed for the next Step as m0bExcAfter
// observes a full entry's, against the pieces it was drawn by on the bottom panel (`drawn`: bit per q->piece) where
// the full entry has the composer's Bottom pieces.
static M0B_TC_CODE void m0bTcExcAfter(M0bTc* t, M0bTcDraw* q, uint32_t drawn) {
    M0bDraw* d = &t->exc;
    uint32_t n = 0;
    for (uint32_t k = 0; q->n > k && COMPOSE_MAX_PIECES > n; k++) {
        const CtrPlacePiece* p = &q->piece[k];
        if ((drawn >> k & 1u) == 0 || p->panel != CTR_PLACE_BOTTOM) continue;
        ComposePiece* c = &d->res.own[n++];
        memset(c, 0, sizeof *c);
        c->panel = COMPOSE_PANEL_BOTTOM;
        c->op = COMPOSE_OP_TRANSLATE;
        c->dx = p->m[4];
        c->dy = p->m[5];
        c->clipRect.x0 = p->clip[0], c->clipRect.y0 = p->clip[1], c->clipRect.x1 = p->clip[2], c->clipRect.y1 = p->clip[3];
    }
    d->res.pieces = d->res.own;
    d->res.count = (uint8_t) n;
    d->refuse = 0;
    d->alpha = q->hasAlpha ? (uint16_t) (M0B_ALPHA_KNOWN | m0bAlphaByte(q->alpha)) : 0u;
    d->exc = q->excE;
    memcpy(d->excBox, q->excBox, sizeof(d->excBox));
    q->excE = nullptr;
    m0bExcAfter(q->r, m0bState, d, M0B_PIECES);
}

#ifdef CTRPORT_DRAWCHECK
// A camera draw's records (CtrDrawpath_twocamCheckBegin/End): the cameras of `mask` as its pieces.
static M0B_TC_CODE void m0bTcCheckBegin(M0bTc* t, M0bTcDraw* q, uint8_t mask) {
    CtrPlaceDraw c;
    q->n = (uint8_t) m0bTcCameraPieces(t, mask, q);
    m0bTcDrawOf(t, q, &c);
    CtrDrawpath_twocamCheckBegin(q->r, &c, q->piece);
}
#define M0B_TC_CHECK_BEGIN(t, q, mask) m0bTcCheckBegin((t), (q), (mask))
#define M0B_TC_CHECK_END(q) CtrDrawpath_twocamCheckEnd((q)->r, (q)->piece, (q)->n)
#else
#define M0B_TC_CHECK_BEGIN(t, q, mask) ((void) 0)
#define M0B_TC_CHECK_END(q) ((void) 0)
#endif

// The frame back on its full entries, from this draw on (see the top).
#ifdef M0B_TC_ID
static M0B_TC_CODE void m0bTcIdShut(M0bTc* t); // (the identity part entry, below the entries)
#endif
static M0B_TC_CODE void m0bTcFall(M0bTc* t, uint32_t why, uint32_t detail) {
#ifdef M0B_TC_ID
    m0bTcIdShut(t); // (its run counted before the fall says or writes anything)
#endif
    Bs* bs = bsState.bs;
    t->n.falls[why]++;
    m0bTcSay(t, why, detail);
    if (bs != nullptr) { M0B_TC_NX_FALL(bs); // (Neon-X's recorded work drawn and its entries given back first: nxRelinquish)
        RendererVtable* o = &bs->outer;
        const RendererVtable* f = &t->full; M0bHgRectFn hr = o->drawRectangle; M0bHgLineFn hl = o->drawLineColor; M0bHgSpriteFn hs = o->drawSprite; // (m0bTcHgFell)
        o->drawSprite = f->drawSprite, o->drawSpritePart = f->drawSpritePart, o->drawSpritePartColor = f->drawSpritePartColor;
        o->drawSpritePos = f->drawSpritePos, o->drawRectangle = f->drawRectangle, o->drawRectangleColor = f->drawRectangleColor;
        o->drawLine = f->drawLine, o->drawLineColor = f->drawLineColor, o->drawTriangle = f->drawTriangle;
        o->drawTriangleFan = f->drawTriangleFan, o->drawLines = f->drawLines, o->drawText = f->drawText;
        o->drawTextColor = f->drawTextColor, o->drawTextUI = f->drawTextUI, o->primitiveEnd = f->primitiveEnd;
        o->drawVertexBuffer = f->drawVertexBuffer, o->clearScreen = f->clearScreen, o->drawTile = f->drawTile;
        o->drawSpriteTiled = f->drawSpriteTiled, o->drawSurface = f->drawSurface, o->drawSurfaceColor = f->drawSurfaceColor;
        o->drawSurfaceTiled = f->drawSurfaceTiled, o->drawTiledPart = f->drawTiledPart;
        CtrDrawpath_twocamClose(bs->renderer); if (t->live) m0bTcHgGo.fell(t, o, hr, hl, hs);
    }
    m0bTcSeenFlush(t);
    if (t->live) m0bState->today = t->legacy, M0B_TC_OFX_FELL(m0bState); // (M0B_T legacy Split's again: the full entries' existing way)
    t->live = 0;
    t->fell = 1;
}

// The pre-pass's UNEXPECTED lines: every event counted (n.sideCut, n.preFell,
// n.lateRefused: the room's m0btc line, and each line says its class's count so far), the first sixteen of a class
// said a battle, and after them the first of each new cause (object, reason, why undecided), sixteen causes a class,
// so a new cause is never hidden behind an old one. A new cause past a full table is in the totals only, and the
// class says so once a room (M0B_TWOCAM_PREPASS_FULL). 0 a draw whose refusing top
// clip was cut to the target's columns (its ink in the side columns, if any, is not drawn); 1 a draw that sent its
// frame to its full entries before any piece was drawn; 2 a piece the draw path refused after the pre-pass admitted
// the draw (the draw's other pieces drawn as they were: `part` says whether one before it was). Class 2 is a fault of
// the pre-pass: the gate wants 0.
static const char m0bTcPreNames[3][33] M0B_TC_RO = { "side columns cut to the target's", "frame to its full entries", "refused after the pre-pass" };
static const char m0bTcUndecided[5][45] M0B_TC_RO = { "", ", undecided: a kind held open", ", undecided: the test's transform", ", undecided: a replay",
                                               ", undecided: a fill, group or transform kind" };
static M0B_TC_CODE void m0bTcPreSay(M0bTc* t, const M0bTcDraw* q, uint32_t kind, uint32_t why, uint32_t undecided, uint32_t at, uint32_t part) {
    const M0b* m = m0bState;
    const Instance* inst = m0bTcInst(q);
    int32_t object = inst != nullptr ? (int32_t) inst->objectIndex : -1;
    uint32_t key = (uint32_t) (object + 1) << 12 | (why & 0xFFu) << 4 | (undecided & 0xFu), n = kind == 0 ? t->n.sideCut : kind == 1 ? t->n.preFell : t->n.lateRefused;
    bool seen = false;
    for (uint32_t i = 0; t->preKeys[kind] > i; i++) seen |= t->preKey[kind][i] == key;
    if (!seen && t->preKeys[kind] < 16u) t->preKey[kind][t->preKeys[kind]++] = key;
    else {
        if (!seen && (t->preFull >> kind & 1u) == 0) {
            t->preFull |= (uint8_t) (1u << kind);
            logInfo("m0btc: room %d group %d: pre-pass %s: cause table full (%u causes), later new causes in the room's total only "
                    "(M0B_TWOCAM_PREPASS_FULL)\n",
                    m != nullptr ? (int) m->battle.room : -1, m != nullptr ? (int) m->battle.group : -1, m0bTcPreNames[kind],
                    (unsigned) t->preKeys[kind]);
        }
        if (t->saidPre[kind] >= 16u) return;
    }
    if (t->saidPre[kind] < 16u) t->saidPre[kind]++;
    logInfo("m0btc: UNEXPECTED room %d group %d frame %u: object %d call %u, piece %u of %u: %s (reason %s%s)%s; %u so far in the room "
            "(game frame %d; M0B_TWOCAM_PREPASS)\n",
            m != nullptr ? (int) m->battle.room : -1, m != nullptr ? (int) m->battle.group : -1, m != nullptr ? (unsigned) m->epoch : 0u,
            (int) object, (unsigned) q->call, (unsigned) at, (unsigned) q->n, m0bTcPreNames[kind],
            CTR_PLACE_NO_GROUP > why || why >= M0B_REASONS ? "none" : m0bRefusalNames[why - CTR_PLACE_NO_GROUP],
            m0bTcUndecided[undecided < 5u ? undecided : 0u], part != 0 ? m0bTcAfterPiece : "", (unsigned) n,
            (int) m0bGameFrame());
}

// A PIECES draw's pre-pass on the draw path, after its beginDraw and before its first piece: every piece's
// admission as the live loop will answer it (CtrDrawpath_twocamSure), so a refusal takes the whole draw's fallback and
// no piece is drawn twice or lost. A side-column refusal (NO_CLIP) has the refusing piece's top clip, that piece's
// only, cut to the target's columns and the draw asked again; a piece already admitted is never changed.
// 0 then: the draw goes on as pieces. A kind held open (undecided 1) that the live loop ends before the draw's
// first piece whatever it is, a group run the draw has no GROUP piece of, is ended now and the draw asked again
// (CtrDrawpath_twocamSettle). Any other refusal, or a refusal the cut cannot answer, is returned: the
// caller ends the brackets with nothing drawn and sends the frame to its full entries, this draw included.
static M0B_TC_CODE uint32_t m0bTcSure(M0bTc* t, M0bTcDraw* q) {
    uint32_t n = q->n, at, undecided, why = CtrDrawpath_twocamSure(q->r, q->piece, n, &at, &undecided), first = n;
    if (why == CTR_PLACE_NO_STATE && undecided == 1u && CtrDrawpath_twocamSettle(q->r))
        why = CtrDrawpath_twocamSure(q->r, q->piece, n, &at, &undecided);
    while (why == CTR_PLACE_NO_CLIP && n > at && CtrDrawpath_twocamSideCut(q->r, &q->piece[at])) {
        if (first == n) first = at;
        why = CtrDrawpath_twocamSure(q->r, q->piece, n, &at, &undecided);
    }
    if (why == 0 && first != n) {
        t->n.sideCut++;
        m0bTcPreSay(t, q, 0, CTR_PLACE_NO_CLIP, 0, first, 0);
    }
    if (why != 0) {
        t->n.preFell++;
        m0bTcPreSay(t, q, 1, why, undecided, at, 0);
    }
    return why;
}

// A draw as pieces: one a camera of `mask`, in camera order (the answer's place where it moves or clips one), through
// the backend's brackets; `reflect` (bit per camera) the cameras whose copies follow the call (m0bTcCopies).
static M0B_TC_CODE uint32_t m0bTcPieces(M0bTc* t, M0bTcDraw* q, const TwoCamDrawAnswer* a, uint8_t mask, uint8_t reflect, bool faded) {
    M0b* m = m0bState;
    uint32_t n = 0, pm = 0, cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    for (uint32_t i = 0; cams > i; i++) {
        if ((mask >> i & 1u) == 0) continue;
        if (!t->pair.cam[i].on && ((a->moved & a->clipped) >> i & 1u) == 0) continue; // an off camera with no place of its own
        if ((reflect >> i & 1u) != 0) q->reflect |= (uint8_t) (1u << n);
        m0bTcPiece(&t->pair, a, i, &q->piece[n], &q->move[n]);
        pm |= 1u << i;
        n++;
    }
    q->n = (uint8_t) n;
    CtrPlaceDraw c;
    m0bTcDrawOf(t, q, &c);
    c.moves = faded || q->reflect != 0 ? nullptr : q->move;
    uint32_t got = m->backend->beginDraw(q->r, &c);
    q->bracket = 1;
    if (got != CTR_PLACE_WHOLE_NONE && n != 0) m0bTcCam(t, (uint8_t) pm, 1);
    if (got == CTR_PLACE_WHOLE) return M0B_TC_ONCE;
    if (got == CTR_PLACE_WHOLE_NONE || n == 0) {
        m->backend->endDraw(q->r);
        q->bracket = 0;
        t->n.none++;
        return M0B_TC_NONE;
    }
    q->next = 0;
    if (m->backend == &CtrPlace_emitter) {
        uint32_t why = m0bTcSure(t, q);
        if (why != 0) {
            m->backend->endDraw(q->r);
            q->bracket = 0;
            m0bTcFall(t, 0, why);
            return M0B_TC_FULL;
        }
    }
    return M0B_TC_PIECES;
}

M0B_TC_ASIDE static inline uint32_t m0bTcEventOf(const VMContext* vm) {
    if (vm == nullptr || vm->currentEventType != EVENT_DRAW) return COMPOSE_EVENT_OTHER;
    int32_t sub = vm->currentEventSubtype;
    return sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW;
}
M0B_TC_ASIDE static inline uint32_t m0bTcObjCall(uint16_t obj, uint32_t ev, uint8_t call) {
    return (uint32_t) obj | (ev << 16) | ((uint32_t) call << 24);
}
M0B_TC_ASIDE static inline bool m0bTcExcTracked(const M0b* m, uint16_t obj) {
    return __builtin_expect(m != nullptr && m->excOn && COMPOSE_MAX_OBJECTS > obj &&
                            (m->excTracked[obj / 32u] >> (obj % 32u) & 1u) != 0, 0);
}
static M0B_TC_CODE void m0bTcCacheStore(M0bTc* t, const ComposeSite* site, uint8_t mask, uint8_t keep, uint8_t place) {
    if (mask == 0 || keep == 0 || place >= COMPOSE_MAX_PLACEMENTS) return;
    t->stores++;
    uint8_t refBit = 0;
    if ((keep & TWOCAM_KEEP_REFLECT) != 0) {
        uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
        for (uint32_t i = 0; cams > i; i++) {
            if ((mask >> i & 1u) == 0) continue;
            const TwoCamCamera* c = &t->pair.cam[i];
            if ((int32_t) c->clip[1] - (int32_t) c->dy < 0 || (int32_t) c->clip[3] - (int32_t) c->dy > 240) {
                refBit = 0x40u;
                break;
            }
        }
    }
    uint8_t pf = (uint8_t) (place | (((keep & 3u) == TWOCAM_KEEP_LANDED) ? 0x20u : 0u) | refBit);
    uint8_t extra = (uint8_t) (((keep & TWOCAM_KEEP_MARGIN) != 0 ? 1u : 0u) | ((keep & TWOCAM_KEEP_STAY) != 0 ? 2u : 0u));
    if ((keep & TWOCAM_KEEP_OBJWIDE) != 0) {
        uint32_t oc = m0bTcObjCall(site->object, site->event, site->call);
        M0bTcObjCache* oe = &t->objCache[(oc ^ (oc >> 7) ^ (oc >> 14)) & (M0B_TC_OBJ_SLOTS - 1u)];
        oe->gen = t->cacheGen;
        oe->objCall = oc;
        oe->mask = mask;
        oe->placeFlags = pf;
        oe->extra = extra;
    } else {
        uint32_t key = Compose_siteKey(site);
        M0bTcKeyCache* ke = &t->keyCache[(site->object ^ key ^ (key >> 16)) & (M0B_TC_KEY_SLOTS - 1u)];
        ke->gen = t->cacheGen;
        ke->key = key;
        ke->object = site->object;
        ke->mask = mask;
        ke->placeFlags = pf;
        ke->extra = extra;
    }
}
static M0B_TC_CODE void m0bTcLatchStore(M0bTc* t, const ComposeSite* site, uint8_t keep, uint8_t place) {
    if (place >= COMPOSE_MAX_PLACEMENTS || (keep & TWOCAM_KEEP_MARGIN) != 0) return;
    t->stores++;
    M0bTcLatchCache* lc = &t->latchCache[place];
    if (lc->gen != t->cacheGen) {
        lc->gen = t->cacheGen;
        lc->ok = 0;
        lc->landedMask = 0;
        lc->unlandedMask = 0;
        lc->landY = -1e9f;
        if (TwoCam_latchHook != nullptr) {
            TwoCamLatchInfo info;
            if (TwoCam_latchHook(&t->pair, place, &info) && info.ok != 0) {
                const ComposeFrame* f = &m0bState->frame;
                lc->ok = 1;
                lc->landedMask = info.landedMask;
                lc->unlandedMask = info.unlandedMask;
                lc->landY = info.minLandRow >= 100000 ? 1e9f : f->viewY + (float) (info.minLandRow - 2) * f->cy;
            }
        }
    }
    if (lc->ok == 0) return;
    uint8_t pf = (uint8_t) (place | 0x20u | 0x80u);
    if ((keep & TWOCAM_KEEP_OBJWIDE) != 0) {
        uint32_t oc = m0bTcObjCall(site->object, site->event, site->call);
        M0bTcObjCache* oe = &t->objCache[(oc ^ (oc >> 7) ^ (oc >> 14)) & (M0B_TC_OBJ_SLOTS - 1u)];
        oe->gen = t->cacheGen;
        oe->objCall = oc;
        oe->mask = lc->landedMask;
        oe->placeFlags = pf;
        oe->extra = 0;
    } else {
        uint32_t key = Compose_siteKey(site);
        M0bTcKeyCache* ke = &t->keyCache[(site->object ^ key ^ (key >> 16)) & (M0B_TC_KEY_SLOTS - 1u)];
        ke->gen = t->cacheGen;
        ke->key = key;
        ke->object = site->object;
        ke->mask = lc->landedMask;
        ke->placeFlags = pf;
        ke->extra = 0;
    }
}
static M0B_TC_CODE void m0bTcRuleTryStore(M0bTc* t, const ComposeSite* site) {
    if (TwoCam_ruleHook == nullptr) return;
    t->stores++;
    uint32_t oc = m0bTcObjCall(site->object, site->event, site->call);
    uint32_t key = Compose_siteKey(site);
    M0bTcRuleCache* re = &t->ruleCache[(oc ^ (oc >> 8) ^ (oc >> 16)) & (M0B_TC_RULE_SLOTS - 1u)];
    if (re->gen == t->cacheGen && re->objCall == oc && (re->callWide != 0 || re->key == key)) return;
    TwoCamFastRule fr;
    re->gen = t->cacheGen;
    re->objCall = oc;
    re->key = key;
    // A tracked object's draw reads its Step sample (m0bTcExcursion): of its rules only an excursion rule, whose branch
    // is that sample's (m0bTcLeanExc proves the rest), is kept; any other stays the full ask's, as before H19. An
    // untracked object has no excursion row (its motion kind would track it: m0bExcAdmit).
    if (TwoCam_ruleHook(&t->pair, site, &fr) && (fr.kind == TWOCAM_RULE_EXCURSION) == m0bTcExcTracked(m0bState, site->object)) {
        re->kind = fr.kind;
        re->callWide = fr.callWide;
        re->straddle = fr.straddle;
        re->marginMask = fr.marginMask;
        re->stay = fr.stay;
        re->wait = fr.wait;
        memcpy(re->mask, fr.mask, sizeof(re->mask));
        memcpy(re->place, fr.place, sizeof(re->place));
        re->line0 = fr.line0;
        re->line1 = fr.line1;
    } else {
        re->callWide = 0;
        re->kind = 0xFFu;
    }
}

// A draw the draw hook answered (drawHookOn): the cameras as they are, its pieces through the backend's brackets,
// the composer's pieces, or nowhere.
static M0B_TC_CODE uint32_t m0bTcAnswer(M0bTc* t, M0bTcDraw* q) {
    const TwoCamDrawAnswer* a = TwoCam_askDraw(&t->pair, m0bTcSite, q, &t->answer);
    t->n.answered++;
    uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    uint8_t mask = (uint8_t) (a->mask & ((1u << cams) - 1u));
    bool extend = false, faded = false;
    uint8_t reflect = 0;
    for (uint32_t i = 0; cams > i; i++) {
        if ((mask >> i & 1u) == 0) continue;
        if (a->extend[i] == COMPOSE_EXTEND_REFLECT) reflect |= (uint8_t) (1u << i);
        else extend |= a->extend[i] != COMPOSE_EXTEND_NONE; // (PANEL_BOTTOM: the full entry's moved triangle)
        faded |= a->alpha[i] != 255u;
    }
    q->inkNone = reflect != 0; // (an extending resolver: no ink for the backend, m0bPlaceWay)
    if (q->copies == 0) reflect = 0; // (no copies: the call's own geometry, as the full entry draws it)
    if (a->route != 0 || q->excFault != 0 || (a->fill & mask) != 0 || extend || (faded && (!q->hasAlpha || q->once))) {
        t->n.routed++;
        CtrDrawpath_twocamClose(q->r);
        return M0B_TC_FULL;
    }
    bool plainGeom = ((a->moved | a->clipped) & mask) == 0 && !faded && (mask & t->mask) == mask;
    if (__builtin_expect(M0B_TC_H2, 1)) { // (no stay keep for a tracked object's draw: its operands read its Step sample)
        uint8_t kf = (a->reserved2[0] & TWOCAM_KEEP_STAY) != 0 && m0bTcExcTracked(m0bState, t->lastSite.object) ? 0u : a->reserved2[0];
        if ((kf & TWOCAM_KEEP_UNLANDED) != 0 || (kf & 3u) == TWOCAM_KEEP_LANDED) {
            m0bTcLatchStore(t, &t->lastSite, kf, a->reserved2[1]);
        } else if (kf != 0 && plainGeom && mask != 0) {
            m0bTcCacheStore(t, &t->lastSite, mask, kf, a->reserved2[1]);
        } else if (kf == 0 && plainGeom && mask != 0 && reflect == 0) {
            m0bTcRuleTryStore(t, &t->lastSite);
        }
    }
    // The cameras that are on, as they are: the set (one call, drawn once per camera), and a part's copies once
    // after it when the set draws them as the pieces would (m0bTcCopiesOnce).
    if (plainGeom && (reflect == 0 || m0bTcCopiesOnce(t, q, mask, reflect))) {
        t->n.plain++;
        if (mask == 0) {
            q->n = 0;
            M0B_TC_CHECK_BEGIN(t, q, 0);
            M0B_TC_CHECK_END(q);
            t->n.none++;
            return M0B_TC_NONE;
        }
        if (!m0bTcUseQ(t, q, mask)) {
            m0bTcFall(t, 0, 0);
            return M0B_TC_FULL;
        }
        m0bTcCam(t, mask, 1);
        M0B_TC_CHECK_BEGIN(t, q, mask);
        q->drawMask = mask;
        return M0B_TC_ONCE;
    }
    t->n.pieced++;
    return m0bTcPieces(t, q, a, mask, reflect, faded);
}

// The next piece of a PIECES draw: true with *out the call's alpha under it (CTR_PLACE_ALPHA_CALL's rule) when the
// caller makes the call now; false after the last, with the brackets closed. A refused piece draws nothing and is
// counted (the backend's record says it was refused). On the draw path every piece the pre-pass decided is placed
// (m0bTcPieces), so a refusal here is a piece it could not decide: counted and said as UNEXPECTED (the gate wants 0).
static M0B_TC_CODE bool m0bTcNext(M0bTcDraw* q, float alpha, float* out) {
    M0b* m = m0bState;
    while (q->n > q->next) {
        const CtrPlacePiece* p = &q->piece[q->next++];
        uint32_t got = m->backend->piece(q->r, p);
        if (got == CTR_PLACE_EMIT) {
            q->emitted |= (uint8_t) (1u << (q->next - 1u));
            double pa = (double) p->alpha;
            *out = !(alpha > 0.0f) ? alpha : alpha >= 1.0f ? (float) (pa / 255.0) : (float) ((double) alpha * pa / 255.0);
            return true;
        }
        if (got >= CTR_PLACE_NO_GROUP) {
            M0bTc* t = m0bTc;
            t->n.refusedPieces++;
            if (m->backend == &CtrPlace_emitter) {
                t->n.lateRefused++;
                m0bTcPreSay(t, q, 2, got, 0, q->next - 1u, q->emitted);
            }
        }
    }
    m->backend->endDraw(q->r);
    q->bracket = 0;
    if (__builtin_expect(q->excE != nullptr, 0)) m0bTcExcAfter(m0bTc, q, q->emitted);
    return false;
}

// A draw the composer sends the existing way while its frame is the cameras' (M0B_T is the camera entries then:
// m->today, m0bTcFrame's). Legacy Split's routing never sees a camera frame's draw: its seam rescue (bsGuard11's
// both screens for the battle's rest) and its layers would put the draw where no camera is (Undying).
// The draw is the full entry's, already numbered and counted there: the cameras draw it as they are. A set the draw
// path cannot draw sends the frame back to its full entries, and this draw the existing way of a composer's frame.
static M0B_TC_CODE uint32_t m0bTcToday(M0bTc* t, M0bTcDraw* q) {
    t->n.today++;
    q->today = 1;
    if (!CtrRenderer_bsAppBound(q->r)) {
        CtrDrawpath_twocamClose(q->r);
        return M0B_TC_ONCE;
    }
    uint8_t mask = t->mask;
    if (__builtin_expect(t->pair.drawHookOn != 0 && TwoCam_drawHook != nullptr, 0)) {
        // The frame's cameras can be the composer's planes (up to three, two on one panel), so
        // "every camera that is on" is no longer PC's image once: a draw with no site is the draw hook's too (it
        // answers TwoCam_fromPlace's cameras seated on the frame's set: a mask and moved/clipped overrides; route,
        // fill, extend and alpha are not read here). Begun as TwoCam_askDraw begins an answer.
        TwoCamDrawAnswer* a = &t->answer;
        memset(a, 0, sizeof *a);
        a->mask = t->mask;
        memset(a->alpha, 255, sizeof a->alpha);
        TwoCam_drawHook(&t->pair, nullptr, a);
        uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
        mask = (uint8_t) (a->mask & ((1u << cams) - 1u));
        if (((a->moved | a->clipped) & mask) != 0 || (mask & t->mask) != mask) {
            uint32_t way = m0bTcPieces(t, q, a, mask, 0, false);
            if (way == M0B_TC_FULL) t->full = t->legacy; // (the pre-pass fell: this draw the existing way, as below)
            return way;
        }
        if (mask == 0) return M0B_TC_NONE;
    }
    if (m0bTcUseQ(t, q, mask)) {
        m0bTcCam(t, mask, 1);
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    t->full = t->legacy;
    return M0B_TC_FULL;
}

// A draw numbered and counted: false for a draw to a surface (no camera: drawn as the game asked).
static inline __attribute__((always_inline)) bool m0bTcCounted(M0bTc* t, Renderer* r) {
    t->seq++;
    if (__builtin_expect(!CtrRenderer_bsAppBound(r), 0)) {
        CtrDrawpath_twocamClose(r);
        t->n.surfaces++;
        return false;
    }
    t->n.draws++;
    return true;
}
// A draw's way (M0B_TC_*). The common case first: no draw hook this frame, the cameras' set already in force.
static inline __attribute__((always_inline)) uint32_t m0bTcOpen(M0bTc* t, M0bTcDraw* q) {
    if (__builtin_expect(t->inFull != 0, 0)) return m0bTcToday(t, q);
    if (!m0bTcCounted(t, q->r)) return M0B_TC_ONCE;
    if (__builtin_expect(t->pair.drawHookOn == 0, 1)) {
        if (__builtin_expect(m0bTcUseQ(t, q, t->mask), 1)) {
            m0bTcCam(t, t->mask, 1);
            M0B_TC_CHECK_BEGIN(t, q, t->mask);
            return M0B_TC_ONCE;
        }
        m0bTcFall(t, 0, 0);
        return M0B_TC_FULL;
    }
    return m0bTcAnswer(t, q);
}
// Hunt #4 H2: per-frame site -> placement -> mask lookup (skips M0bTcDraw clear + TwoCam_askDraw + TwoCamSpec_draw).
M0B_TC_ASIDE static inline int32_t m0bTcSpriteFast(const M0b* m, int32_t tpag) {
    if (0 > tpag || m->sprites == nullptr || (uint32_t) tpag >= m->spriteItems || m->sprites[tpag] >= M0B_TWO_SPRITES) return -1;
    return m->sprites[tpag];
}
M0B_TC_ASIDE static inline __attribute__((always_inline)) bool m0bTcFastObj(const M0b* m, const VMContext* vm, const Instance* inst, uint16_t* outObj) { // (inlined in Neon-X's hot entries)
    if (__builtin_expect(vm == nullptr || inst == nullptr || inst->objectIndex < 0 || inst->objectIndex >= COMPOSE_MAX_OBJECTS, 0)) {
        *outObj = COMPOSE_NO_OBJECT;
        return true;
    }
    uint32_t own = (uint32_t) inst->objectIndex;
    if (__builtin_expect((!inst->siteAsked && m->creates && (m->scoped[own / 32u] >> (own % 32u) & 1u) != 0) ||
                         (m->sited[own / 32u] >> (own % 32u) & 1u) != 0 || m0bSansSpeechInst(m, inst), 0))
        return false;
    *outObj = (uint16_t) m0bRuleSiteOf(inst->siteObject, own);
    return true;
}
M0B_TC_ASIDE static inline __attribute__((used)) uint32_t m0bTcFastKey(const M0b* m, uint32_t ev, uint8_t call, int32_t tpag) { // (used: kept, H19)
    uint32_t asset = (uint32_t) m0bTcSpriteFast(m, tpag);
    if (asset >> 16) asset = ~0u;
    return ev | ((uint32_t) call << 8) | (asset << 16);
}
// A part's bottom past the view's top margin row, viewY + 2.5 cy, without DrawPC: true when the
// part's quick box is TAKEN (so DrawPC gives the part a box, ACTUAL) and a row DrawPC's bottom is at or below
// (ctrTcqPart's pc[4], mapped to the room as m0bDrawRoom maps DrawPC's; cy above 0 keeps the order) is past that row,
// so DrawPC's bottom is. *outTop and *outBot are then rows the box's top and bottom are at or below.
static M0B_CD_CODE bool m0bTcPartPast(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys,
                                      float alpha, float* outTop, float* outBot) {
    const M0b* m = m0bState;
    if (!M0B_TC_QUICK || m == nullptr || !m->composed || m0bMode != M0B_PLACED || !(m->frame.cy > 0.0f)) return false;
    const float part[4] = { sx, sy, sw, sh };
    float pc[5];
    if (CtrDrawpath_twocamQuickPart(r, tpag, part, x, y, xs, ys, alpha, pc) != CTR_TCQ_TAKEN) return false;
    float low = m->frame.viewY + pc[4] * m->frame.cy;
    if (!(low > m->frame.viewY + 2.5f * m->frame.cy)) return false;
    m0bPendLast = 0; // (as m0bPartBox leaves it for a box DrawPC gives)
    *outTop = m->frame.viewY + pc[1] * m->frame.cy;
    *outBot = low;
    return true;
}
// A part's rows as the full ask tells the composer them: m0bPartBox, as m0bTcPlace calls it (a turned part is UNKNOWN
// there), under a plain world (else m0bRuleBounds tells the composer UNKNOWN). Its callers ask one thing of them,
// whether the bottom is past the view's top margin row: where the quick box proves that (m0bTcPartPast), the rows
// are rows the box's are at or below, and DrawPC is not asked.
M0B_TC_ASIDE static inline bool m0bTcPartYBounds(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys,
                                    float alpha, uint32_t* unknown, float* outTop, float* outBot) {
    if (!m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m)) return false;
    if (m0bTcPartPast(r, tpag, sx, sy, sw, sh, x, y, xs, ys, alpha, outTop, outBot)) return true;
    float b[4];
    if (m0bPartBox(b, r, tpag, sx, sy, sw, sh, x, y, xs, ys, 0.0f, alpha) != COMPOSE_BOUNDS_ACTUAL || b[0] > b[2]) {
        (*unknown)++;
        return false;
    }
    *outTop = b[1];
    *outBot = b[3];
    return true;
}
// A REFLECT part's kept answer and its guard (m0bTcLookupCore's need 2; keepMode is the entry's: 32 when it was kept
// with TWOCAM_KEEP_MARGIN). TwoCamSpec_draw keeps a REFLECT answer only when the draw's key alone placed it (KEYWIDE,
// no operand read, no placement that gates or lands: twocamspec.c), the composer culls no piece of a draw whose
// resolver extends (compose.h, "cull"), and a REFLECT draw's ink is none (m0bTcInkOf). Under a plain world the part's
// box then decides nothing the full ask answers but the margin's offer: an entry with the margin's need asks it (its
// bottom past the view's top margin row), any other asks none and leaves no
// refused box's number, as m0bPartBox leaves it for a box DrawPC gives.
M0B_TC_ASIDE static inline bool m0bTcReflectFree(uint8_t keepMode, const Renderer* r) {
    if (keepMode == 32 || !m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m)) return false;
    m0bPendLast = 0;
    return true;
}
typedef struct {
    uint8_t mask;
    uint8_t place;
    uint8_t hitKind;   // 1: obj, 2: key, 3: row, 4: cb, 5: reflect, 6: unlanded
    uint8_t keepMode;  // 1: plain, 2: landed, 8: unlanded, 16: row
    uint8_t ruleBr;
    const M0bTcRuleCache* rule;
} M0bTcFastHit;
M0B_TC_ASIDE static inline bool m0bTcEvalRule(const M0bTcRuleCache* re, const Instance* inst, bool hasBounds, float bTop, float bBot, float pad,
                                 float marginTestY, float viewY, M0bTcFastHit* hit) {
    if (re->kind == 1u) {
        float iy = (inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex) ? (float) inst->y : 0.0f;
        uint32_t br = iy >= re->line0 ? 0u : 1u;
        if ((re->marginMask >> br & 1u) != 0 && (!hasBounds || !(marginTestY > viewY + pad))) return false;
        hit->mask = re->mask[br];
        hit->place = re->place[br];
        hit->hitKind = 3;
        hit->keepMode = (uint8_t) (((re->marginMask >> br & 1u) != 0) ? 48u : 16u);
        hit->ruleBr = (uint8_t) br;
        hit->rule = re;
        return hit->mask != 0;
    }
    if (re->kind == 2u && hasBounds) {
        float loLine = (re->straddle != 0 && re->line1 < re->line0) ? re->line1 : re->line0;
        uint32_t br;
        if (bTop >= re->line0 + pad) br = 0u;
        else if (bBot <= loLine - pad) br = 1u;
        else return false;
        if ((re->marginMask >> br & 1u) != 0 && !(marginTestY > viewY + pad)) return false;
        hit->mask = re->mask[br];
        hit->place = re->place[br];
        hit->hitKind = 4;
        hit->keepMode = 0;
        hit->rule = re;
        return hit->mask != 0;
    }
    return false;
}
// A fast answer's test of a sprite's rows (m0bTcSpriteRows): the rule's branch on them (m0bTcEvalRule with the fast
// path's pad and margin: 2.5 cy, the top against the view's row), or, rule null, top > lo and bottom < hi. Each test
// only ever asks whether the top lies at or below a row or the bottom at or above one, so a box that holds the full
// ask's box and passes it means the full ask's box passes it too, on the same branch: a rule's upper branch needs the
// top at or below line0 + pad, its lower one the bottom at or above loLine - pad (loLine <= line0), and the full box's
// top is above its bottom.
typedef struct {
    const M0bTcRuleCache* rule;
    const Instance* inst;
    M0bTcFastHit* hit;
    float lo, hi;
} M0bTcRowTest;
M0B_TC_ASIDE static inline bool m0bTcRowPass(const M0b* m, const M0bTcRowTest* q, float top, float bot) {
    if (q->rule != nullptr) return m0bTcEvalRule(q->rule, q->inst, true, top, bot, 2.5f * m->frame.cy, top, m->frame.viewY, q->hit);
    return top > q->lo && q->hi > bot;
}
// The fast row test must use the same sprite bounds and bounds kind as the full placement lookup.
// Like m0bTcPlace, it uses m0bSpriteBox when it needs the exact bounds. In
// placed mode that box is the renderer's (CtrRenderer_m0bDrawPC: the corners after gridSnapQuad, drawSymmetric's step,
// Smart's axes or shift, mapped back to room rows), which is not the texture rectangle's transform; a box the renderer
// cannot prove (shaderFx, a palette, Smart's verdict still to come, a cold copy, ...) is UNKNOWN, and the composer then
// takes the resolver's `unknown` placement (G255's buster ring: arena, not ring_top), so the draw is asked (counted in
// *unknown when given). The tests before it are the ones under which the full ask's bounds ARE that box: plain world
// (m0bRuleBounds leaves an ACTUAL box as it is) and m0bFastFar (= m0bRuleQuadFar: no frame-box promotion in
// m0bTcQuad; a turned sprite is always far there, and its box is DrawPC's turned corners, as m0bTcPlace asks it). A
// refused box leaves m0bSpriteBox's refusal record, which the full ask then makes again.
// Two stages (for the price of the box: 522 fast box calls at asr 4802, ~0.97 kI each): in placed mode
// the quick ink first (CtrDrawpath_twocamQuickPC with the run group's memo, ctr_twocam_quick.h). TAKEN means DrawPC gives
// this draw a box (the kind is ACTUAL: every DrawPC refusal, a shader effect included, is a reason, asked each time
// from the renderer as it stands) and the quick box holds it, mapped to rows the way m0bDrawRoom maps DrawPC's (cy > 0:
// the order kept). If that box passes q, the full box does (M0bTcRowTest), and no box is asked; else the full box is.
M0B_TC_ASIDE static inline bool m0bTcSpriteRows(M0bTc* t, Renderer* r, const M0b* m, int32_t tpag, float x, float y, float ox, float oy, float xs,
                                   float ys, float ang, float alpha, uint32_t* unknown, const M0bTcRowTest* q) {
    if (tpag < 0 || r->dataWin == nullptr || (uint32_t) tpag >= r->dataWin->tpag.count) return false;
    if (!m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m)) return false;
    if (m0bFastOdd(x) || m0bFastOdd(y) || m0bFastOdd(ox) || m0bFastOdd(oy) || m0bFastOdd(xs) || m0bFastOdd(ys) || m0bFastOdd(ang))
        return false;
    if (!m0bFastFar(m, x, y, ox, oy, xs, ys, ang)) return false;
    if (M0B_TC_QUICK && m->composed && m0bMode == M0B_PLACED && m->frame.cy > 0.0f) {
        const float g[5] = { ox, oy, xs, ys, ang };
        float pc[4];
        if (CtrDrawpath_twocamQuickTight(r, tpag, x, y, g, alpha, pc, t->qmemo) == CTR_TCQ_TAKEN &&
            m0bTcRowPass(m, q, m->frame.viewY + pc[1] * m->frame.cy, m->frame.viewY + pc[3] * m->frame.cy)) {
            m0bPendLast = 0; // (as m0bSpriteBox leaves it for a box DrawPC gives, ctr_m0b.inc:1836)
            t->n.quickRows++;
            return true;
        }
    }
    float b[4];
    if (m0bSpriteBox(b, r, tpag, x, y, ox, oy, xs, ys, ang, alpha) != COMPOSE_BOUNDS_ACTUAL || b[0] > b[2]) {
        if (unknown != nullptr) (*unknown)++;
        return false;
    }
    return m0bTcRowPass(m, q, b[1], b[3]);
}
// Core fast-path lookup for non-bounds calls (also used for plain & INSTANCE_ROW hits).
static M0B_TC_CODE bool m0bTcLookupCore(M0bTc* t, const M0b* m, const VMContext* vm, const Instance* inst, uint8_t call, int32_t tpag,
                                        bool isPart, M0bTcFastHit* hit, uint8_t* outNeedBounds, uint16_t* outObj, uint32_t* outObjCall,
                                        uint32_t* outKey, uint8_t* outUnlandPlace, const M0bTcRuleCache** outCbRule) {
    *outNeedBounds = 0;
    uint16_t obj;
    if (!m0bTcFastObj(m, vm, inst, &obj)) {
        *outNeedBounds = 0xFFu;
        t->n.leanMissSited++;
        return false;
    }
    uint32_t gen = t->cacheGen;
    uint32_t ev = m0bTcEventOf(vm);
    uint32_t oc = m0bTcObjCall(obj, ev, call);
    *outObj = obj;
    *outObjCall = oc;
    const M0bTcObjCache* oe = &t->objCache[(oc ^ (oc >> 7) ^ (oc >> 14)) & (M0B_TC_OBJ_SLOTS - 1u)];
    uint8_t foundMask = 0, pf = 0, extra = 0, hkind = 0;
    if (__builtin_expect(oe->gen == gen && oe->objCall == oc, 1)) {
        foundMask = oe->mask;
        pf = oe->placeFlags;
        extra = oe->extra;
        hkind = 1;
    } else {
        uint32_t key = m0bTcFastKey(m, ev, call, tpag);
        *outKey = key;
        const M0bTcKeyCache* ke = &t->keyCache[(obj ^ key ^ (key >> 16)) & (M0B_TC_KEY_SLOTS - 1u)];
        if (ke->gen == gen && ke->object == obj && ke->key == key) {
            foundMask = ke->mask;
            pf = ke->placeFlags;
            extra = ke->extra;
            hkind = 2;
        }
    }
    if (hkind != 0) {
        uint8_t place = pf & 31u;
        if ((pf & 0x20u) != 0) {
            if (inst != nullptr && CtrM0b_landed(inst)) {
                if (foundMask == 0) { // landed answer is pieced/custom
                    t->n.declined[M0B_TC_DECLINE_LANDED]++;
                    return false;
                }
                hit->mask = foundMask;
                hit->place = place;
                hit->hitKind = hkind;
                hit->keepMode = 2;
                return true;
            }
            if ((pf & 0x80u) != 0) {
                *outNeedBounds = 1; // caller may check unlanded latchCache[place]
                *outUnlandPlace = place;
                return false;
            }
            t->n.leanMissUnland++;
            return false;
        }
        if ((pf & 0x40u) != 0 && isPart) {
            *outNeedBounds = 2; // caller must verify REFLECT interior guard when the entry has the margin's need (m0bTcReflectFree)
            hit->keepMode = (uint8_t) ((extra & 1u) != 0 ? 32u : 1u);
            hit->mask = foundMask;
            hit->place = place;
            return false;
        }
        if (foundMask == 0) return false; // (not reached: m0bTcCacheStore keeps no mask 0, and latch entries have 0x20)
        if ((extra & 1u) != 0) {
            *outNeedBounds = (extra & 2u) != 0 ? 5 : 4; // caller must verify margin guard (bTop > viewY + pad); 5: a stay keep's, its top
            hit->mask = foundMask;
            hit->place = place;
            hit->hitKind = hkind;
            hit->keepMode = (extra & 2u) != 0 ? 0 : 32; // (a stay keep's run position gives its batch no scan: each later one its own guard)
            return false;
        }
        hit->mask = foundMask;
        hit->place = place;
        hit->hitKind = hkind;
        hit->keepMode = 1;
        return true;
    }
    const M0bTcRuleCache* re = &t->ruleCache[(oc ^ (oc >> 8) ^ (oc >> 16)) & (M0B_TC_RULE_SLOTS - 1u)];
    if (re->gen == gen && re->objCall == oc && re->kind != 0 && re->kind != 0xFFu) {
        bool keyOk = re->callWide != 0 || re->key == *outKey;
        if (keyOk) {
            if (re->kind == 1u) {
                float iy = (inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex) ? (float) inst->y : 0.0f;
                uint32_t br = iy >= re->line0 ? 0u : 1u;
                if ((re->marginMask >> br & 1u) == 0) {
                    hit->mask = re->mask[br];
                    hit->place = re->place[br];
                    hit->hitKind = 3;
                    hit->keepMode = 16;
                    hit->ruleBr = (uint8_t) br;
                    hit->rule = re;
                    if (hit->mask == 0) t->n.declined[M0B_TC_DECLINE_ROW]++;
                    return hit->mask != 0;
                }
                *outNeedBounds = 3; // INSTANCE_ROW branch needs margin guard
                *outCbRule = re;
                return false;
            }
            if (re->kind == 2u) {
                *outNeedBounds = 3; // caller may evaluate CALL_BOUNDS
                *outCbRule = re;
                return false;
            }
        }
    }
    t->n.leanMissMiss++;
    return false;
}
// A cache entry's guard (outNeedBounds 1..5) the caller could not prove: the draw goes to the full ask.
M0B_TC_ASIDE static inline void m0bTcDecline(M0bTc* t, uint8_t need) {
    if (need == 1) t->n.declined[M0B_TC_DECLINE_LATCH]++;
    else if (need == 2) t->n.declined[M0B_TC_DECLINE_REFLECT]++;
    else if (need == 3) t->n.declined[M0B_TC_DECLINE_BOUNDS]++;
    else if (need == 4) t->n.declined[M0B_TC_DECLINE_MARGIN]++;
    else if (need == 5) t->n.declined[M0B_TC_DECLINE_STAY]++;
}
#define M0B_TC_ASK 0xFFu
M0B_TC_ASIDE static inline uint32_t m0bTcLeanCommit(M0bTc* t, Renderer* r, const M0bTcFastHit* hit) {
    t->seq++;
    t->n.draws++;
    t->n.answered++;
    t->n.plain++;
    t->n.leanHits++;
    if (hit->hitKind == 1) t->n.leanObjHits++;
    else if (hit->hitKind == 2) t->n.leanKeyHits++;
    else if (hit->hitKind == 3) t->n.leanRowHits++;
    else if (hit->hitKind == 4) t->n.leanCbHits++;
    else if (hit->hitKind == 5) t->n.leanRefHits++;
    else if (hit->hitKind == 6) t->n.leanUnlandHits++;
    t->seenAdd[hit->place]++;
    t->seenDirty = 1;
    // A dual camera puts the draw by its ink, which needs the draw's record (M0bTcDraw): the entry makes it and
    // m0bTcInkWay opens the set. A REFLECT hit's ink is none (m0bPlaceWay under an extending resolver): its set is the
    // one CtrDrawpath_twocamUse gives.
    if (__builtin_expect(hit->hitKind != 5 && (m0bTcDual(t, r) & hit->mask) != 0, 0)) {
        t->inkMask = hit->mask;
        return M0B_TC_INK;
    }
    if (__builtin_expect(CtrDrawpath_twocamUse(r, hit->mask), 1)) {
        m0bTcCam(t, hit->mask, 1);
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    return M0B_TC_FULL;
}
#ifndef CTRPORT_DRAWCHECK // the lean hooks' only callers (m0bTcLean*, below) ask the whole way in a draw-check build
static M0B_TC_CODE uint32_t m0bTcLeanHook(M0bTc* t, Renderer* r, uint8_t call, int32_t tpag) {
    if (__builtin_expect(!CtrRenderer_bsAppBound(r), 0)) {
        t->seq++;
        CtrDrawpath_twocamClose(r);
        t->n.surfaces++;
        return M0B_TC_ONCE;
    }
    const M0b* m = m0bState;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    M0bTcFastHit hit;
    uint8_t need = 0, uplace = 0;
    uint16_t obj = 0;
    uint32_t oc = 0, key = 0;
    const M0bTcRuleCache* cbRule = nullptr;
    if (!m0bTcLookupCore(t, m, vm, inst, call, tpag, false, &hit, &need, &obj, &oc, &key, &uplace, &cbRule)) {
        if (need == 1) t->n.leanMissUnland++;
        else if (need != 0) t->n.leanMissMiss++;
        m0bTcDecline(t, need);
        return M0B_TC_ASK;
    }
    return m0bTcLeanCommit(t, r, &hit);
}
// ---[ EXC_LEAN: a tracked object's own sprite draw by its excursion rule ]---
// The composer's read of a record (Compose_excursionRead) and the Step top m0bTcExcursion makes (M0B_XS_GRIDTOP), each
// through a load the compiler cannot fold: a new caller of either here changed the order GCC expands z_battlesplit.c's
// functions in (m0bExcFrame, the read's other caller, moved in .text_m0b; m0bSpriteGridBox, the top's callee, swapped
// places with m0bDrawRoom), so neither gains one (as m0bTcHgGo).
static uint32_t (*const volatile m0bTcExcRead)(const ComposeExcursion* s, uint32_t lifetime, uint32_t step, uint8_t* active) M0B_TC_RO =
    Compose_excursionRead;
static uint32_t (*const volatile m0bTcExcTop)(float* r, Renderer* renderer, const TexturePageItem* t, float x, float y, float originX,
                                              float originY, float xscale, float yscale, float angleDeg, const float* grid) M0B_TC_RO =
    M0B_XS_GRIDTOP;
// A draw the ordinary tables missed (m0bTcLookupCore) whose objCall has an EXCURSION rule (m0bTcRuleTryStore, from a
// full ask of the same call this frame): each branch's placement is one whatever the draw's row or box, and the
// branch is the Step sample's active bit (Compose_specRule). The full ask of such a draw (m0bTcAnswer) reads that bit
// in m0bTcExcursion/m0bExcBefore from the draw's own box: here the draw is taken only where every part of that ask is
// proved without it, and each part's answer is the full ask's:
// - the read: the draw is the instance's own sprite (its item's sprite is the instance's; INSTANCE, SPRITE and SKULL
//   motion sample on it), and the top m0bExcBefore holds the sample against is made as m0bTcExcursion makes it
//   (M0B_XS_GRIDTOP of the same item, inputs and Step grid: the kept sample box's top where the cache has this draw's,
//   else the box made; either is m0bSpriteGridBox's top, so the cache decides nothing). The turn is known and the
//   instance's live record (m0bExcFind: its address, id, object and motion kind) holds this Step's sample with that
//   top, so m0bExcBefore's own-draw check passes; the record is no drawSelf one (e->self 0: its ownTop, which this draw
//   would set from the exact box, is read only by a drawSelf instance's later calls); the read (lifetime and Step) is
//   SAMPLED. A first view of an executed Step, under no lingering copy, held pass or second view, with no recorder note:
//   m0bExcBefore's own draw then marks the record (e->own) and counts the read, and nothing else;
// - the box: the quick ask (CtrDrawpath_twocamQuickPC) is TAKEN, so DrawPC gives the draw a box (ACTUAL), the quick box
//   holds it and its inner box (ctrTcqInner) is held by it, side by side; mapped as m0bDrawRoom maps DrawPC's (cy, cx
//   over 0 keep the order) they bound the exact room box the full ask's operands carry. Plain world, upright, and far
//   (m0bRuleQuadFar: no frame box replaces the bounds, m0bTcQuad);
// - the placement (TwoCamSpec_draw, Compose_specPlace): the branch's, unless the draw takes its stay twin (it holds the
//   whole view: proved not when the outer box misses a side) or the margin's answer (wholly above the view: proved
//   not when the inner box's bottom is under the view's top); a placement that waits on a landing gives its answer as
//   it is to a landed instance, and none lands (an unlanded one is asked);
// - the cameras: the branch's mask (TwoCam_ruleHook: plain, on, at full alpha). A dual camera's put is the quick box's
//   where it settles it (m0bTcQuickSettle's test: the outer box in the same dual cameras as all of them, or as its inner
//   box), as it puts the draw as the exact box would;
// - the Bottom observation (m0bTcShut, m0bExcAfter): m0bBottomInk over the mask's Bottom cameras, as m0bTcExcAfter
//   builds them, is monotone in the box side by side (the scissor's cut and each strict clip test), so a hit of the
//   inner box is the exact box's hit and a miss of the outer box its miss. The two disagreeing: asked.
// Anything not proved asks the whole way (M0B_TC_ASK, counted by its reason in n.exc) before any state is touched. A
// taken draw is numbered and counted as the full ask counts it, its placement credited (seenAdd), its set put; only
// after the set is in force are the record's marks, the read's counts and the observation made, once. A refused set
// sends the frame to its full entries (M0B_TC_FULL, as m0bTcLeanCommit), whose entry reads this draw itself.
static __attribute__((noinline, section(".text_exclean"))) uint32_t m0bTcLeanExc(M0bTc* t, Renderer* r, const Instance* inst, uint16_t obj, uint32_t oc, int32_t tpag, float x,
                                         float y, float ox, float oy, float xs, float ys, float ang, float alpha) {
    const M0bTcRuleCache* re = &t->ruleCache[(oc ^ (oc >> 8) ^ (oc >> 16)) & (M0B_TC_RULE_SLOTS - 1u)];
    M0b* m = m0bState;
    if (re->gen != t->cacheGen || re->objCall != oc || re->kind != TWOCAM_RULE_EXCURSION ||
        (re->callWide == 0 && re->key != m0bTcFastKey(m, (oc >> 16) & 0xFFu, COMPOSE_CALL_SPRITE, tpag)))
        return M0B_TC_ASK; // (no excursion rule: m0bTcLookupCore's miss, counted there)
    const Runner* runner = r->runner;
    const DataWin* dw = r->dataWin;
    const ComposeFrame* f = &m->frame;
    uint32_t why = M0B_TC_EXC_STATE;
    if (!m->composed || m0bMode != M0B_PLACED || m0bLingerNow != nullptr || m0bhHold.heldPass != 0 || runner == nullptr ||
        runner->viewCurrent != 0 || inst == nullptr || inst->objectIndex < 0 || COMPOSE_MAX_OBJECTS <= inst->objectIndex ||
        !m0bTcExcTracked(m, obj) || &CtrM0b_excursionNote != nullptr || !(f->cx > 0.0f && f->cy > 0.0f) || dw == nullptr ||
        dw != runner->dataWin || !m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m) || ang != 0.0f || m0bFastOdd(x) || m0bFastOdd(y) ||
        m0bFastOdd(ox) || m0bFastOdd(oy) || m0bFastOdd(xs) || m0bFastOdd(ys) || !m0bFastFar(m, x, y, ox, oy, xs, ys, ang))
        goto ask;
    why = M0B_TC_EXC_SAMPLE;
    const float g[5] = { ox, oy, xs, ys, ang };
    uint32_t kind = Compose_motionKind(m->admission.interval, obj);
    int32_t asset = m0bTcSpriteFast(m, tpag);
    float box[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    M0bExc* e;
    uint8_t active = 0;
    if ((kind != COMPOSE_MOTION_INSTANCE && kind != COMPOSE_MOTION_SPRITE && kind != COMPOSE_MOTION_SKULL) || asset < 0 ||
        asset != inst->spriteIndex || !m->excTurnKnown || (uint32_t) tpag >= dw->tpag.count ||
        m0bTcExcTop(box, r, &dw->tpag.items[tpag], x, y, g[0], g[1], g[2], g[3], g[4], m->excGrid) != COMPOSE_BOUNDS_ACTUAL ||
        (e = m0bExcFind(m, inst, kind, false)) == nullptr || e->self != 0 || !e->rec.sampled || e->rec.step != m->excStep ||
        !(e->top == box[1]) || m0bTcExcRead(&e->rec, e->lifetime, m->excStep, &active) != COMPOSE_MOTION_SAMPLED)
        goto ask;
    uint32_t br = active != 0 ? 1u : 0u;
    uint8_t mask = re->mask[br], place = re->place[br];
    why = M0B_TC_EXC_MASK;
    if (mask == 0) goto ask;
    why = M0B_TC_EXC_UNLANDED;
    if ((re->wait >> br & 1u) != 0 && !CtrM0b_landed(inst)) goto ask;
    why = M0B_TC_EXC_QUICK;
    float pc[4], in[4];
    if (!M0B_TC_QUICK || CtrDrawpath_twocamQuickPC(r, tpag, x, y, g, alpha, pc, t->qmemo) != CTR_TCQ_TAKEN) goto ask;
    CtrDrawpath_twocamQuickInner(r, pc, in);
    const float outer[4] = { f->viewX + pc[0] * f->cx, f->viewY + pc[1] * f->cy, f->viewX + pc[2] * f->cx, f->viewY + pc[3] * f->cy };
    const float inner[4] = { f->viewX + in[0] * f->cx, f->viewY + in[1] * f->cy, f->viewX + in[2] * f->cx, f->viewY + in[3] * f->cy };
    why = M0B_TC_EXC_STAY; // (takesStay's sides: the exact box holds no more than the outer one)
    if ((re->stay >> br & 1u) != 0 && !(outer[0] > f->viewX || outer[1] > f->viewY || f->viewR > outer[2] || f->viewB > outer[3])) goto ask;
    why = M0B_TC_EXC_MARGIN; // (Compose_specPlace's wholly above: the exact bottom is at or under the inner one)
    if ((re->marginMask >> br & 1u) != 0 && !(inner[3] > f->viewY)) goto ask;
    why = M0B_TC_EXC_EDGE;
    uint8_t dual = (uint8_t) (m0bTcDual(t, r) & mask);
    if (dual != 0) {
        uint8_t inMask = CtrDrawpath_twocamIn(r, mask, 15, pc);
        if (inMask != dual && CtrDrawpath_twocamIn(r, mask, 15, in) != inMask) goto ask;
    }
    why = M0B_TC_EXC_BOTTOM;
    // The Bottom pieces the full way observes the draw by: the mask's cameras that are on, as pieces (m0bTcCameraPieces),
    // those on the bottom panel (m0bTcExcAfter), in t->exc as m0bTcExcAfter fills it (between draws nothing reads it).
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
        p->clipRect.x0 = c->clip[0], p->clipRect.y0 = c->clip[1], p->clipRect.x1 = c->clip[2], p->clipRect.y1 = c->clip[3];
    }
    d->res.pieces = d->res.own;
    d->res.count = (uint8_t) n;
    d->refuse = 0;
    d->alpha = (uint16_t) (M0B_ALPHA_KNOWN | m0bAlphaByte(alpha));
    bool observe = false;
    if (n != 0 && m0bBottomInk(r, m, d, UINT32_MAX, outer)) {
        if (!m0bBottomInk(r, m, d, UINT32_MAX, inner)) goto ask;
        observe = true;
    }
    // Taken: numbered, counted and credited as the full ask (m0bTcOpen, m0bTcAnswer, TwoCamSpec_draw's seen), then the set.
    t->seq++;
    t->n.draws++;
    t->n.answered++;
    t->n.plain++;
    t->seenAdd[place]++;
    t->seenDirty = 1;
    if (dual != 0) t->n.inkDraws++;
    if (__builtin_expect(!(dual != 0 ? CtrDrawpath_twocamUseInk(r, mask, 15, pc) : CtrDrawpath_twocamUse(r, mask)), 0)) {
        t->n.exc[M0B_TC_EXC_FELL]++;
        m0bTcFall(t, 0, 0);
        return M0B_TC_FULL;
    }
    m0bTcCam(t, mask, 1);
    m0bPendLast = 0; // (as m0bSpriteBox leaves it for a box DrawPC gives)
    // The set is in force: m0bExcBefore's marks and counts for an own draw (its top equal to the sample's), then the
    // observation m0bExcAfter makes after the draw (nothing between reads the record).
    e->own = 1;
    m->excReads++;
    if (active != 0) {
        m->excActive++;
        if (0 > m->excFirstActive) m->excFirstActive = (int32_t) m->excStep;
        m->excLastActive = (int32_t) m->excStep;
    }
    if (observe) {
        uint32_t status = Compose_excursionObserveBottom(&e->rec, e->lifetime, m->excStep);
        if (status == COMPOSE_MOTION_SAMPLED) m->excObserved++, t->n.exc[M0B_TC_EXC_OBSERVED]++;
        else m->excFault[M0B_EXC_FAULTS > status ? status : 0]++;
    }
    t->n.exc[M0B_TC_EXC_TAKEN]++;
    return M0B_TC_ONCE;
ask:
    t->n.exc[why]++;
    return M0B_TC_ASK;
}
static M0B_TC_CODE uint32_t m0bTcLeanSpriteHook(M0bTc* t, Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                                float ang, float alpha) {
    if (__builtin_expect(!CtrRenderer_bsAppBound(r), 0)) {
        t->seq++;
        CtrDrawpath_twocamClose(r);
        t->n.surfaces++;
        return M0B_TC_ONCE;
    }
    const M0b* m = m0bState;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    M0bTcFastHit hit;
    uint8_t need = 0, uplace = 0;
    uint16_t obj = 0;
    uint32_t oc = 0, key = 0;
    const M0bTcRuleCache* cbRule = nullptr;
    if (m0bTcLookupCore(t, m, vm, inst, COMPOSE_CALL_SPRITE, tpag, false, &hit, &need, &obj, &oc, &key, &uplace, &cbRule))
        return m0bTcLeanCommit(t, r, &hit);
    if (need == 0) return m0bTcLeanExc(t, r, inst, obj, oc, tpag, x, y, ox, oy, xs, ys, ang, alpha);
    if (need == 1) {
        const M0bTcLatchCache* lc = &t->latchCache[uplace];
        const M0bTcRowTest q = { nullptr, nullptr, nullptr, -1.0e30f, lc->landY };
        if (lc->gen == t->cacheGen && lc->ok != 0 && !m0bTcExcTracked(m, obj) &&
            m0bTcSpriteRows(t, r, m, tpag, x, y, ox, oy, xs, ys, ang, alpha, &t->n.boxUnknown, &q)) {
            hit.mask = lc->unlandedMask;
            hit.place = uplace;
            hit.hitKind = 6;
            return m0bTcLeanCommit(t, r, &hit);
        }
        t->n.leanMissUnland++;
        m0bTcDecline(t, need);
        return M0B_TC_ASK;
    }
    if (need == 3 && cbRule != nullptr) {
        const M0bTcRowTest q = { cbRule, inst, &hit, 0.0f, 0.0f };
        if (m0bTcSpriteRows(t, r, m, tpag, x, y, ox, oy, xs, ys, ang, alpha, &t->n.boxUnknown, &q))
            return m0bTcLeanCommit(t, r, &hit);
        t->n.leanMissMiss++;
        m0bTcDecline(t, need);
    } else if (need == 4 || need == 5) { // (5, a stay keep: the same row, the top below the view's top + 2.5 rows)
        const M0bTcRowTest q = { nullptr, nullptr, nullptr, m->frame.viewY + 2.5f * m->frame.cy, 1.0e30f };
        if (m0bTcSpriteRows(t, r, m, tpag, x, y, ox, oy, xs, ys, ang, alpha, &t->n.boxUnknown, &q))
            return m0bTcLeanCommit(t, r, &hit);
        t->n.leanMissMiss++;
        m0bTcDecline(t, need);
    }
    return M0B_TC_ASK;
}
static M0B_TC_CODE uint32_t m0bTcLeanPartHook(M0bTc* t, Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh, float x, float y,
                                              float xs, float ys, float ang, float px, float py, uint32_t color, float alpha) {
    if (__builtin_expect(!CtrRenderer_bsAppBound(r), 0)) {
        t->seq++;
        CtrDrawpath_twocamClose(r);
        t->n.surfaces++;
        return M0B_TC_ONCE;
    }
    const M0b* m = m0bState;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    M0bTcFastHit hit;
    uint8_t need = 0, uplace = 0;
    uint16_t obj = 0;
    uint32_t oc = 0, key = 0;
    const M0bTcRuleCache* cbRule = nullptr;
    if (m0bTcLookupCore(t, m, vm, inst, COMPOSE_CALL_SPRITE, tpag, true, &hit, &need, &obj, &oc, &key, &uplace, &cbRule))
        return m0bTcLeanCommit(t, r, &hit);
    if (need == 2 && hit.mask != 0) {
        if (ang == 0.0f && sw > 0.0f && sh > 0.0f && ys > 0.0f && xs != 0.0f && !m0bTcExcTracked(m, obj) &&
            !m0bFastOdd(sx) && !m0bFastOdd(sy) && !m0bFastOdd(sw) && !m0bFastOdd(sh) &&
            !m0bFastOdd(x) && !m0bFastOdd(y) && !m0bFastOdd(xs) && !m0bFastOdd(ys)) {
            const ComposeFrame* f = &m->frame;
            float pTop, pBot;
            if (m0bTcReflectFree(hit.keepMode, r) ||
                (m0bTcPartYBounds(r, tpag, sx, sy, sw, sh, x, y, xs, ys, alpha, &t->n.boxUnknown, &pTop, &pBot) && pBot > f->viewY + 2.5f * f->cy)) {
                const ComposeExtendPart part = { sx, sy, sw, sh, x, y, xs, ys };
                ComposeExtendPart copies[COMPOSE_EXTEND_REFLECT_MAX];
                ComposeExtendPart extra[COMPOSE_EXTEND_REFLECT_MAX];
                uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
                uint32_t shown = 0, copyN = 0;
                int32_t shownCam = -1;
                for (uint32_t i = 0; cams > i; i++) {
                    if ((hit.mask >> i & 1u) == 0 || !t->pair.cam[i].on) continue;
                    const TwoCamCamera* c = &t->pair.cam[i];
                    if ((int32_t) c->clip[1] - (int32_t) c->dy >= 0 && (int32_t) c->clip[3] - (int32_t) c->dy <= 240) continue;
                    ComposePiece pc;
                    memset(&pc, 0, sizeof pc);
                    pc.panel = c->panel == TWOCAM_PANEL_BOTTOM ? COMPOSE_PANEL_BOTTOM : COMPOSE_PANEL_TOP;
                    pc.op = COMPOSE_OP_TRANSLATE;
                    pc.alpha = 255u;
                    pc.dx = (float) c->dx;
                    pc.dy = (float) c->dy;
                    pc.clipRect.x0 = c->clip[0];
                    pc.clipRect.y0 = c->clip[1];
                    pc.clipRect.x1 = c->clip[2];
                    pc.clipRect.y1 = c->clip[3];
                    uint32_t got = m0bRuleExtendPart(COMPOSE_EXTEND_REFLECT, 0.0f, &part, &pc, f->viewY, f->cy, shown == 0 ? copies : extra);
                    if (got != 0) {
                        shown++;
                        if (shown > 1) break;
                        copyN = got;
                        shownCam = (int32_t) i;
                    }
                }
                bool ok = shown == 0;
                if (shown == 1 && shownCam >= 0) {
                    ok = true;
                    const TwoCamCamera* p = &t->pair.cam[shownCam];
                    for (uint32_t j = 0; cams > j; j++) {
                        if ((int32_t) j == shownCam || (hit.mask >> j & 1u) == 0 || !t->pair.cam[j].on) continue;
                        const TwoCamCamera* o = &t->pair.cam[j];
                        if (o->panel == p->panel && o->clip[0] < p->clip[2] && p->clip[0] < o->clip[2] &&
                            o->clip[1] < p->clip[3] && p->clip[1] < o->clip[3]) {
                            ok = false;
                            break;
                        }
                    }
                }
                if (ok) {
                    hit.hitKind = 5;
                    uint32_t res = m0bTcLeanCommit(t, r, &hit);
                    if (res != M0B_TC_ONCE) return res;
                    BS_IN->drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
                    for (uint32_t k = 0; copyN > k; k++) {
                        const ComposeExtendPart* e = &copies[k];
                        BS_IN->drawSpritePart(r, tpag, e->sx, e->sy, e->sw, e->sh, e->x, e->y, e->xs, e->ys, 0.0f, 0.0f, 0.0f, color, alpha);
                    }
                    return M0B_TC_NONE;
                }
            }
        }
        t->n.leanMissMiss++;
        m0bTcDecline(t, need);
        return M0B_TC_ASK;
    }
    if ((need == 4 || need == 5) && hit.mask != 0) { // (5, a stay keep: its top past the row, not its bottom)
        float pTop, pBot;
        if (ang == 0.0f && sw > 0.0f && sh > 0.0f && ys > 0.0f && !m0bFastOdd(y) && !m0bFastOdd(sh * ys) &&
            m0bTcPartYBounds(r, tpag, sx, sy, sw, sh, x, y, xs, ys, alpha, &t->n.boxUnknown, &pTop, &pBot) &&
            (need == 5 ? pTop : pBot) > m->frame.viewY + 2.5f * m->frame.cy)
            return m0bTcLeanCommit(t, r, &hit);
        t->n.leanMissMiss++;
        m0bTcDecline(t, need);
        return M0B_TC_ASK;
    }
    if (need == 1) t->n.leanMissUnland++;
    else if (need != 0) t->n.leanMissMiss++;
    m0bTcDecline(t, need);
    return M0B_TC_ASK;
}
static M0B_TC_CODE uint32_t m0bTcLeanRectHook(M0bTc* t, Renderer* r, float x1, float y1, float x2, float y2, bool outline) {
    if (__builtin_expect(!CtrRenderer_bsAppBound(r), 0)) {
        t->seq++;
        CtrDrawpath_twocamClose(r);
        t->n.surfaces++;
        return M0B_TC_ONCE;
    }
    const M0b* m = m0bState;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    uint8_t call = outline ? COMPOSE_CALL_PRIMITIVE : COMPOSE_CALL_RECT;
    M0bTcFastHit hit;
    uint8_t need = 0, uplace = 0;
    uint16_t obj = 0;
    uint32_t oc = 0, key = 0;
    const M0bTcRuleCache* cbRule = nullptr;
    if (m0bTcLookupCore(t, m, vm, inst, call, -1, false, &hit, &need, &obj, &oc, &key, &uplace, &cbRule))
        return m0bTcLeanCommit(t, r, &hit);
    if ((need == 3 && cbRule != nullptr) || need == 4 || need == 5) {
        if (m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m) && !m0bFastOdd(x1) && !m0bFastOdd(y1) && !m0bFastOdd(x2) && !m0bFastOdd(y2)) {
            float low, high;
            (void) m0bRuleRect(outline, &low, &high);
            float bTop = (y1 < y2 ? y1 : y2) - low;
            float bBot = (y1 < y2 ? y2 : y1) + high;
            if (need == 4 || need == 5) { // (5, a stay keep: its top below the view's top)
                if ((need == 5 ? bTop : bBot) > m->frame.viewY + 0.5f) return m0bTcLeanCommit(t, r, &hit);
            } else if (m0bTcEvalRule(cbRule, inst, true, bTop, bBot, 0.5f, bBot, m->frame.viewY, &hit)) {
                return m0bTcLeanCommit(t, r, &hit);
            }
        }
        t->n.leanMissMiss++;
        m0bTcDecline(t, need);
        return M0B_TC_ASK;
    }
    if (need == 1) t->n.leanMissUnland++;
    m0bTcDecline(t, need);
    return M0B_TC_ASK;
}
#endif // !CTRPORT_DRAWCHECK (the lean hooks)
// The same way without the draw's record (M0bTcDraw: 380+ bytes zeroed and the call's geometry stored, every draw,
// before the hook test), where nothing reads it: no draw hook this frame (or a
// cache hit with the hook on), not inside a full entry, no draw-check records.
static inline __attribute__((always_inline)) uint32_t m0bTcLean(M0bTc* t, Renderer* r, uint8_t call, int32_t tpag) {
#ifdef CTRPORT_DRAWCHECK
    (void) t, (void) r, (void) call, (void) tpag;
    return M0B_TC_ASK; // (every camera draw has its records)
#else
    if (__builtin_expect(t->inFull != 0, 0)) return M0B_TC_ASK;
    if (__builtin_expect(t->pair.drawHookOn != 0, 0)) {
        if (__builtin_expect(!M0B_TC_H2, 0)) return M0B_TC_ASK;
        return m0bTcLeanHook(t, r, call, tpag);
    }
    if (__builtin_expect((m0bTcDual(t, r) & t->mask) != 0, 0)) return M0B_TC_ASK; // (the draw's ink: its record, m0bTcOpen)
    if (!m0bTcCounted(t, r)) return M0B_TC_ONCE;
    if (__builtin_expect(CtrDrawpath_twocamUse(r, t->mask), 1)) {
        m0bTcCam(t, t->mask, 1);
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    return M0B_TC_FULL;
#endif
}
static inline __attribute__((always_inline)) uint32_t m0bTcLeanSprite(M0bTc* t, Renderer* r, int32_t tpag, float x, float y, float ox, float oy,
                                                                      float xs, float ys, float ang, float alpha) {
#ifdef CTRPORT_DRAWCHECK
    (void) t, (void) r, (void) tpag, (void) x, (void) y, (void) ox, (void) oy, (void) xs, (void) ys, (void) ang, (void) alpha;
    return M0B_TC_ASK;
#else
    if (__builtin_expect(t->inFull != 0, 0)) return M0B_TC_ASK;
    if (__builtin_expect(t->pair.drawHookOn != 0, 0)) {
        if (__builtin_expect(!M0B_TC_H2, 0)) return M0B_TC_ASK;
        return m0bTcLeanSpriteHook(t, r, tpag, x, y, ox, oy, xs, ys, ang, alpha);
    }
    if (__builtin_expect((m0bTcDual(t, r) & t->mask) != 0, 0)) return M0B_TC_ASK;
    if (!m0bTcCounted(t, r)) return M0B_TC_ONCE;
    if (__builtin_expect(CtrDrawpath_twocamUse(r, t->mask), 1)) {
        m0bTcCam(t, t->mask, 1);
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    return M0B_TC_FULL;
#endif
}
static inline __attribute__((always_inline)) uint32_t m0bTcLeanPart(M0bTc* t, Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh,
                                                                    float x, float y, float xs, float ys, float ang, float px, float py,
                                                                    uint32_t color, float alpha) {
#ifdef CTRPORT_DRAWCHECK
    (void) t, (void) r, (void) tpag, (void) sx, (void) sy, (void) sw, (void) sh, (void) x, (void) y, (void) xs, (void) ys, (void) ang;
    (void) px, (void) py, (void) color, (void) alpha;
    return M0B_TC_ASK;
#else
    if (__builtin_expect(t->inFull != 0, 0)) return M0B_TC_ASK;
    if (__builtin_expect(t->pair.drawHookOn != 0, 0)) {
        if (__builtin_expect(!M0B_TC_H2, 0)) return M0B_TC_ASK;
        return m0bTcLeanPartHook(t, r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
    }
    if (__builtin_expect((m0bTcDual(t, r) & t->mask) != 0, 0)) return M0B_TC_ASK;
    if (!m0bTcCounted(t, r)) return M0B_TC_ONCE;
    if (__builtin_expect(CtrDrawpath_twocamUse(r, t->mask), 1)) {
        m0bTcCam(t, t->mask, 1);
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    return M0B_TC_FULL;
#endif
}
static inline __attribute__((always_inline)) uint32_t m0bTcLeanRect(M0bTc* t, Renderer* r, float x1, float y1, float x2, float y2, bool outline) {
#ifdef CTRPORT_DRAWCHECK
    (void) t, (void) r, (void) x1, (void) y1, (void) x2, (void) y2, (void) outline;
    return M0B_TC_ASK;
#else
    if (__builtin_expect(t->inFull != 0, 0)) return M0B_TC_ASK;
    if (__builtin_expect(t->pair.drawHookOn != 0, 0)) {
        if (__builtin_expect(!M0B_TC_H2, 0)) return M0B_TC_ASK;
        return m0bTcLeanRectHook(t, r, x1, y1, x2, y2, outline);
    }
    if (__builtin_expect((m0bTcDual(t, r) & t->mask) != 0, 0)) return M0B_TC_ASK;
    if (!m0bTcCounted(t, r)) return M0B_TC_ONCE;
    if (__builtin_expect(CtrDrawpath_twocamUse(r, t->mask), 1)) {
        m0bTcCam(t, t->mask, 1);
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    return M0B_TC_FULL;
#endif
}
// The end of a draw made once: the backend's brackets (a WHOLE answer), or the camera draw's records; and an own
// tracked draw's Bottom observation (every piece of a WHOLE answer, the cameras of a plain one).
static inline __attribute__((always_inline)) void m0bTcShut(M0bTcDraw* q) {
    if (__builtin_expect(q->bracket != 0, 0)) { // (a today draw's too: its plane pieces, m0bTcToday)
        m0bState->backend->endDraw(q->r);
        if (__builtin_expect(q->excE != nullptr, 0)) m0bTcExcAfter(m0bTc, q, (1u << q->n) - 1u);
        return;
    }
    if (__builtin_expect(q->today != 0, 0)) return; // (the full entry's draw: its records are the full entry's)
#ifdef CTRPORT_DRAWCHECK
    if (CtrRenderer_bsAppBound(q->r)) M0B_TC_CHECK_END(q);
#endif
    if (__builtin_expect(q->excE != nullptr, 0)) {
        q->n = (uint8_t) m0bTcCameraPieces(m0bTc, q->drawMask, q);
        m0bTcExcAfter(m0bTc, q, (1u << q->n) - 1u);
    }
}

// A draw going to the frame's full entry: one numbering for the frame (the full entry resolves it as the number
// m0bTcOpen gave it, and the draws after a fall go on from there), and its excursion read handed over (m0bTcExcTake).
// A full entry's own existing-way draw inside it (m0bTcToday's fall) keeps the outer draw's number.
static M0B_TC_CODE void m0bTcFullBegin(M0bTc* t, M0bTcDraw* q) {
    if (t->inFull++ != 0) return;
    m0bState->sequence = t->seq - 1u;
    m0bTcExcHand = q;
}
static M0B_TC_CODE void m0bTcFullEnd(M0bTc* t) {
    if (--t->inFull != 0) return;
    m0bTcExcHand = nullptr;
    if (m0bState->sequence > t->seq) t->seq = m0bState->sequence; // (a copy the full entry showed took its own number)
}

// A lingering copy in a live camera frame (CtrM0b_lingerDrawTo -> m0bLingerSprite, the runner's ask between two
// drawables, so in command order): the adapter's own draw, as a route draw is. The cameras' set comes off (its
// pieces go through the backend's brackets, BS_IN), and m0bBefore numbers the copy after the frame's draws so far
// (m->sequence from t->seq; END takes it back, so m0bTcDone's count and the hold's read include it). A frame that
// draws a copy is not kept for a hold (m0bLingerSprite's M0BH_NO_LINGER, as outside the cameras). After a fall the
// frame's numbering is m->sequence's already: nothing to do.
static M0B_TC_CODE bool m0bTcLingerBegin(M0b* m, Renderer* r) {
    M0bTc* t = m0bTc;
    if (t == nullptr || t->live == 0) return false;
    CtrDrawpath_twocamClose(r);
    m->sequence = t->seq;
    t->n.lingers++;
    return true;
}
static M0B_TC_CODE void m0bTcLingerEnd(M0b* m) {
    M0bTc* t = m0bTc;
    if (m->sequence > t->seq) t->seq = m->sequence;
}

// A lean hit whose mask has a dual camera (M0B_TC_INK: m0bTcLeanCommit numbered and counted it): its set, put by the
// draw's ink now that its record is made.
static M0B_TC_CODE uint32_t m0bTcInkWay(M0bTc* t, M0bTcDraw* q) {
    uint8_t mask = t->inkMask;
    if (__builtin_expect(m0bTcUseInk(t, q, mask), 1)) {
        m0bTcCam(t, mask, 1);
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    return M0B_TC_FULL;
}
// An entry's way after its head (w_) and record q: the head's, or asked of q.
#define M0B_TC_WAY(q) (w_ == M0B_TC_ASK ? m0bTcOpen(t_, &(q)) : w_ == M0B_TC_INK ? m0bTcInkWay(t_, &(q)) : w_)

// An entry's head, before its record: `call` makes the inner table's call with alpha `a_` (the lean way, m0bTcLean).
#define M0B_TC_LEAN(r, alpha, ck, tp, call)                                     \
    M0bTc* const t_ = m0bTc;                                                    \
    float a_ = (alpha);                                                         \
    const uint32_t w_ = m0bTcLean(t_, (r), (uint8_t) (ck), (int32_t) (tp));     \
    if (__builtin_expect(w_ == M0B_TC_ONCE, 1)) {                               \
        call;                                                                   \
        return;                                                                 \
    }
// An entry's body after its head and record: `call` as above, `full` the frame's full entry's call.
#define M0B_TC_GO(q, alpha, call, full)                                                 \
    do {                                                                                \
        switch (M0B_TC_WAY(q)) {                                                        \
        case M0B_TC_ONCE: call; m0bTcShut(&(q)); return;                                \
        case M0B_TC_FULL: m0bTcFullBegin(t_, &(q)); full; m0bTcFullEnd(t_); return;     \
        case M0B_TC_PIECES: while (m0bTcNext(&(q), (alpha), &a_)) call; return;         \
        default: return;                                                                \
        }                                                                               \
    } while (0)

static M0B_TC_CODE void m0bTcDrawSprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang, uint32_t color,
                                        float alpha) {
    tpag = m0bNapstaDrawItem(m0bState, r, tpag); // (G20 Split's full body, as m0bDrawSprite's: every way below draws this item)
    M0bTc* const t_ = m0bTc;
    float a_ = alpha;
    const uint32_t w_ = m0bTcLeanSprite(t_, r, tpag, x, y, ox, oy, xs, ys, ang, alpha);
    if (__builtin_expect(w_ == M0B_TC_ONCE, 1)) {
        BS_IN->drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, a_);
        return;
    }
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = 1, q.g[0] = ox, q.g[1] = oy, q.g[2] = xs, q.g[3] = ys, q.g[4] = ang;
    M0B_TC_GO(q, alpha, BS_IN->drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, a_),
              m0bTc->full.drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha));
}
// The part entry: M0B_TC_GO's ways, with the REFLECT copies of each drawing piece after its call (m0bTcCopies): the
// set's one piece that shows copies, or each piece's in its bracket.
static M0B_TC_CODE void m0bTcDrawSpritePart(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys,
                                            float ang, float px, float py, uint32_t color, float alpha) {
    M0bTc* const t_ = m0bTc;
    float a_ = alpha;
    const uint32_t w_ = m0bTcLeanPart(t_, r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
    if (__builtin_expect(w_ == M0B_TC_ONCE, 1)) {
        BS_IN->drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, a_);
        return;
    }
    if (w_ == M0B_TC_NONE) return;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = 2, q.copies = 1, q.g[0] = sx, q.g[1] = sy, q.g[2] = sw, q.g[3] = sh, q.g[4] = xs, q.g[5] = ys, q.g[6] = ang;
    switch (M0B_TC_WAY(q)) {
    case M0B_TC_ONCE:
        BS_IN->drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, a_);
        if (__builtin_expect(q.reflect != 0 && q.bracket == 0, 0)) m0bTcCopies(&q, (uint32_t) __builtin_ctz(q.reflect), color, a_);
        m0bTcShut(&q);
        return;
    case M0B_TC_FULL:
        m0bTcFullBegin(t_, &q);
        m0bTc->full.drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
        m0bTcFullEnd(t_);
        return;
    case M0B_TC_PIECES:
        while (m0bTcNext(&q, alpha, &a_)) {
            BS_IN->drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, a_);
            if ((q.reflect >> (q.next - 1u) & 1u) != 0) m0bTcCopies(&q, q.next - 1u, color, a_);
        }
        return;
    default:
        return;
    }
}
#ifdef M0B_TC_ID
// ---[ The quick laser fight's identity frames (Old's builds) ]---
// One owner decision a frame. m0bTcFrame asks the specials (nxIdAsk -> TwoCamSpec_identity) only for a frame of R147's
// quick fight entry (room 147, group 307: its own room and group, nxIdScope) that every later step would give to the
// identity; the specials' take (the composer's whole frame, one camera at the top panel's identity, no observers,
// groups, entrant or reaction rows or native strike; TwoCamSpec_identityTaken) is then the decision, and nothing after
// it can refuse: nxBeginFrame counts the frame and leaves it to the cameras' own entries, unrecorded (m0bTcIdCertify).
// A frame not asked, or refused, is the stock one: its cameras as nominated, recorded by Neon-X. On an owned frame ~938
// of the ~962 draws come through the camera part entry from two loops: a typed region's draw_sprite_part (the lava's
// 640 rows) and the runner's tile runs. Each went through m0bTcDrawSpritePart, its lean head, the lean hook,
// m0bTcLookupCore's walk and m0bTcLeanCommit, CtrRenderer_bsAppBound and CtrDrawpath_twocamUse before the renderer's
// own part draw (BS_IN). With the draw hook on, the front table's part entry is m0bTcIdPart, which answers a draw two
// ways before the camera part entry:
// - direct (m0bTcIdDirect): the object table's entry (m0bTcLookupCore's first probe) for this frame's generation, its
//   mask the frame's one camera, no landed, reflect, unlanded, margin or stay flag, the frame's dual cameras asked
//   (none in the mask: no ink put). Its effects are m0bTcLeanCommit's for that hit, in its order: the draw numbered
//   and counted as a lean object hit, its placement credited to the next frame's cameras (seenAdd), the set put
//   (CtrDrawpath_twocamUse) and the camera run counted, or the frame's fall (FULL, the part entry's full way) where the
//   draw path refuses the set. Every test before the number is a read: a draw it does not take has had nothing done
//   and goes to the camera part entry, as it did.
// - the run (m0bTcIdWhy): a draw direct took starts a run with what its answer read. A later draw whose every such
//   input is still as it was has the same answer and is given exactly the direct effects in its order (the number, the
//   camera run, the seen credit, then BS_IN's call), with no lookup; the draw counts are added when the
//   run ends (m0bTcIdFold: nothing reads them before). Any other draw ends the run with nothing done and is asked
//   direct, as above.
// No other entry and no other frame changes: the camera part entry and every lean head are as they are. The part entry
// goes back (m0bTcIdShut) at the frame's start and end, a fall, a strip run (its route compares the part entry) and
// the report, and a front table holding it with no frame certified gets the camera part entry again there and at any
// call (a kept copy). Culling, clips, batches, target, texture and every draw path state are the renderer's own.
bool CtrDrawpath_twocamHeld(Renderer* renderer, uint8_t mask);
static void m0bTcIdPart(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys, float ang,
                        float px, float py, uint32_t color, float alpha);
// The run's draws in the adapter's counts, as m0bTcLeanCommit counts each, and the run ended.
static inline void m0bTcIdFold(M0bTc* t) {
    M0bTcIdRun* w = &t->idRun;
    uint32_t n = w->n;
    w->on = 0, w->n = 0;
    t->n.draws += n, t->n.answered += n, t->n.plain += n, t->n.leanHits += n, t->n.leanObjHits += n;
#ifndef CTRPORT_M0B_T1
    t->idRepeats += n;
#endif
}
// The frame's identity part entry ended: its run counted, and the camera part entry back on every table holding it.
static M0B_TC_CODE void m0bTcIdShut(M0bTc* t) {
    m0bTcIdFold(t);
#ifdef CTRPORT_QUICK_REPEAT
    if (t->idCert) {
        CtrQuick_repeat = nullptr;
        CtrQuick_access.front = nullptr;
    }
#endif
    t->idCert = 0;
    RendererVtable* o = t->idFront;
    t->idFront = nullptr;
    if (o != nullptr && o->drawSpritePart == m0bTcIdPart) o->drawSpritePart = m0bTcDrawSpritePart;
    Bs* bs = bsState.bs;
    if (__builtin_expect(bs != nullptr && bs->outer.drawSpritePart == m0bTcIdPart, 0)) bs->outer.drawSpritePart = m0bTcDrawSpritePart;
}
// An owned frame's table (nxBeginFrame's last act on it, Neon-X's entries not taken; o is the front, bs->outer, its
// part entry the camera one m0bTcFrame just put): the identity part entry where the draw hook is on (it answers from
// the hook's tables). With it off every draw goes the cameras' way as it is, which the camera part entry does.
static M0B_TC_CODE void m0bTcIdCertify(M0bTc* t, RendererVtable* o) {
    if (t->pair.drawHookOn == 0) return;
    t->idCert = 1, t->idFront = o;
    o->drawSpritePart = m0bTcIdPart;
#ifdef CTRPORT_QUICK_REPEAT
    CtrQuick_access = (CtrQuickAccess){
        .front = o, .inner = &BS_IN, .eager = m0bTcIdPart, .run = &t->idRun,
        .creates = &m0bState->creates, .stores = &t->stores, .gen = &t->cacheGen,
        .inFull = &t->inFull, .camMask = &t->camMask, .seq = &t->seq, .camRun = &t->camRun,
        .seenAdd = t->seenAdd, .seenDirty = &t->seenDirty,
    };
    CtrQuick_repeat = CtrQuick_backend;
#endif
}
// A part draw's direct answer (above): M0B_TC_ONCE with its set in force, M0B_TC_FULL after the fall, or M0B_TC_ASK
// with nothing done. A taken draw starts a run (m0bTcIdWhy).
static M0B_TC_CODE uint32_t m0bTcIdDirect(M0bTc* t, Renderer* r) {
    const int16_t dual = t->dual;
    const uint8_t mask = t->mask;
    if (__builtin_expect(t->live == 0 || dual < 0 || (dual & mask) != 0 || !CtrRenderer_bsAppBound(r), 0)) return M0B_TC_ASK;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    uint16_t obj;
    if (!m0bTcFastObj(m0bState, vm, inst, &obj)) return M0B_TC_ASK;
    const uint32_t oc = m0bTcObjCall(obj, m0bTcEventOf(vm), COMPOSE_CALL_SPRITE);
    const M0bTcObjCache* e = &t->objCache[(oc ^ (oc >> 7) ^ (oc >> 14)) & (M0B_TC_OBJ_SLOTS - 1u)];
    if (e->gen != t->cacheGen || e->objCall != oc || e->mask != mask || (e->placeFlags & 0xE0u) != 0 || e->extra != 0) return M0B_TC_ASK;
    t->seq++;
    t->n.draws++;
    t->n.answered++;
    t->n.plain++;
    t->n.leanHits++;
    t->n.leanObjHits++;
    t->seenAdd[e->placeFlags & 31u]++;
    t->seenDirty = 1;
    if (__builtin_expect(CtrDrawpath_twocamUse(r, mask), 1)) {
        m0bTcCam(t, mask, 1);
#ifndef CTRPORT_M0B_T1
        t->idDirects++;
#endif
        if (vm != nullptr) {
            M0bTcIdRun* w = &t->idRun;
            w->mask = mask, w->place = (uint8_t) (e->placeFlags & 31u);
            w->vm = vm;
            w->evType = vm->currentEventType, w->evSub = vm->currentEventSubtype;
            w->own = inst != nullptr ? inst->objectIndex : -1;
            w->siteObject = inst != nullptr ? inst->siteObject : 0, w->siteAsked = inst != nullptr ? inst->siteAsked : 0;
            w->creatorObject = inst != nullptr ? inst->creatorObject : 0;
            w->creates = (uint8_t) m0bState->creates;
            w->stores = t->stores, w->gen = t->cacheGen;
            w->on = 1;
        }
        return M0B_TC_ONCE;
    }
    m0bTcFall(t, 0, 0);
    return M0B_TC_FULL;
}
// True when the open run takes this draw as m0bTcIdDirect would. It tests what can move while a run is open; the rest
// of the direct answer's and its lean head's inputs move only where the part entry is shut first: t->live (m0bTcFall,
// m0bTcFrame, m0bTcDone, m0bTcReport), t->mask and t->pair.drawHookOn (m0bTcFrame and Neon-X's frame begin, under it),
// t->dual (m0bTcFrame sets -1; m0bTcDual writes it only while below 0, and the run's first draw needed it at or above
// 0). The draw's renderer has its set held as CtrDrawpath_twocamUse's fast way holds it (the draw path's own predicate,
// CtrDrawpath_twocamHeld) and the application surface bound (as m0bTcIdDirect asks it); the camera run is m0bTcCam's.
static inline __attribute__((always_inline)) bool m0bTcIdWhy(const M0bTc* t, Renderer* r) {
    const M0bTcIdRun* w = &t->idRun;
    if (!m0bTcIdSame(w, &m0bState->creates)) return false;
    if (t->stores != w->stores || t->cacheGen != w->gen || t->inFull != 0 || !M0B_TC_H2) return false;
    return CtrDrawpath_twocamHeld(r, w->mask);
}
// The front table's drawSpritePart on a certified frame.
static M0B_TC_CODE void m0bTcIdPart(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys,
                                    float ang, float px, float py, uint32_t color, float alpha) {
    M0bTc* const t = m0bTc;
    M0bTcIdRun* const w = &t->idRun;
    if (__builtin_expect(w->on != 0, 1)) {
        if (__builtin_expect(m0bTcIdWhy(t, r), 1)) {
            t->seq++;
            w->n++;
            m0bTcCam(t, w->mask, 1);
            t->seenAdd[w->place]++;
            t->seenDirty = 1;
            BS_IN->drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
            return;
        }
        m0bTcIdFold(t);
    }
    uint32_t way = M0B_TC_ASK;
    if (__builtin_expect(t->idCert == 0, 0)) m0bTcIdShut(t); // (a kept copy, called after the frame's part entry ended)
    else if (t->inFull == 0 && M0B_TC_H2) way = m0bTcIdDirect(t, r); // (the draw hook: certified on, as the frame keeps it)
    if (__builtin_expect(way == M0B_TC_ONCE, 1)) {
        BS_IN->drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
        return;
    }
    if (way == M0B_TC_ASK) {
        m0bTcDrawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
        return;
    }
    // (M0B_TC_FULL: the camera part entry's full way, as it takes a lean head's FULL)
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = 2, q.copies = 1, q.g[0] = sx, q.g[1] = sy, q.g[2] = sw, q.g[3] = sh, q.g[4] = xs, q.g[5] = ys, q.g[6] = ang;
    m0bTcFullBegin(t, &q);
    m0bTc->full.drawSpritePart(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, color, alpha);
    m0bTcFullEnd(t);
}
#endif
static M0B_TC_CODE void m0bTcDrawSpritePartColor(Renderer* r, int32_t tpag, float sx, float sy, float sw, float sh, float x, float y, float xs,
                                                 float ys, float ang, float px, float py, uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4,
                                                 float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_SPRITE, tpag, BS_IN->drawSpritePartColor(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, c1, c2, c3, c4, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, alpha, 1);
    q.kind = 2, q.g[0] = sx, q.g[1] = sy, q.g[2] = sw, q.g[3] = sh, q.g[4] = xs, q.g[5] = ys, q.g[6] = ang;
    M0B_TC_GO(q, alpha, BS_IN->drawSpritePartColor(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, c1, c2, c3, c4, a_),
              m0bTc->full.drawSpritePartColor(r, tpag, sx, sy, sw, sh, x, y, xs, ys, ang, px, py, c1, c2, c3, c4, alpha));
}
static M0B_TC_CODE void m0bTcDrawSpritePos(Renderer* r, int32_t tpag, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                                           float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_SPRITE, tpag, BS_IN->drawSpritePos(r, tpag, x1, y1, x2, y2, x3, y3, x4, y4, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x1, y1, alpha, 1);
    M0B_TC_QUAD(q, 0.0f, 0.0f, x1, y1, x2, y2, x3, y3, x4, y4);
    M0B_TC_GO(q, alpha, BS_IN->drawSpritePos(r, tpag, x1, y1, x2, y2, x3, y3, x4, y4, a_),
              m0bTc->full.drawSpritePos(r, tpag, x1, y1, x2, y2, x3, y3, x4, y4, alpha));
}
static M0B_TC_CODE void m0bTcDrawRectangle(Renderer* r, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    M0bTc* const t_ = m0bTc;
    float a_ = alpha;
    const uint32_t w_ = m0bTcLeanRect(t_, r, x1, y1, x2, y2, outline);
    if (__builtin_expect(w_ == M0B_TC_ONCE, 1)) {
        BS_IN->drawRectangle(r, x1, y1, x2, y2, color, a_, outline);
        return;
    }
    M0bTcDraw q = M0B_TC_Q(r, outline ? COMPOSE_CALL_PRIMITIVE : COMPOSE_CALL_RECT, -1, x1, y1, alpha, 1);
    q.kind = 3, q.g[0] = x2, q.g[1] = y2, q.g[2] = outline ? 1.0f : 0.0f;
    M0B_TC_GO(q, alpha, BS_IN->drawRectangle(r, x1, y1, x2, y2, color, a_, outline), m0bTc->full.drawRectangle(r, x1, y1, x2, y2, color, alpha, outline));
}
static M0B_TC_CODE void m0bTcDrawRectangleColor(Renderer* r, float x1, float y1, float x2, float y2, uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4,
                                                float alpha, bool outline) {
    M0bTc* const t_ = m0bTc;
    float a_ = alpha;
    const uint32_t w_ = m0bTcLeanRect(t_, r, x1, y1, x2, y2, outline);
    if (__builtin_expect(w_ == M0B_TC_ONCE, 1)) {
        BS_IN->drawRectangleColor(r, x1, y1, x2, y2, c1, c2, c3, c4, a_, outline);
        return;
    }
    M0bTcDraw q = M0B_TC_Q(r, outline ? COMPOSE_CALL_PRIMITIVE : COMPOSE_CALL_RECT, -1, x1, y1, alpha, 1);
    q.kind = 3, q.g[0] = x2, q.g[1] = y2, q.g[2] = outline ? 1.0f : 0.0f;
    M0B_TC_GO(q, alpha, BS_IN->drawRectangleColor(r, x1, y1, x2, y2, c1, c2, c3, c4, a_, outline),
              m0bTc->full.drawRectangleColor(r, x1, y1, x2, y2, c1, c2, c3, c4, alpha, outline));
}

// ---[ The kept last draw in a camera frame (ctr_m0b.inc m0bRetainSprite, m0bRetainReplay) ]---
// For G94's dialogue fade: if the camera frames kept nothing, the balloon would never
// come back under the whiteout. The keep and the replay are the per-draw entries' (m0bDrawSprite's
// m0bRetainSprite, m0bDrawRectangle's m0bRetainReplay). While the interval's slot is open (m0bRetainOn), m0bTcFrame puts
// these two entries in front of the camera ones: a drawSprite whose object the kept row can answer (Compose_objectHasRow),
// and a rectangle whose object the fill's row can answer while the slot holds a draw (kept or armed), go to the frame's
// full entry, numbered as the camera draws are (m0bTcFullBegin) with the cameras' set closed first; there the composer
// places them, keeps the draw, or draws it again under the fill, as without cameras. Every other draw is the camera
// entry's. A run's batch and plainAt see a front that is not m0bTcDrawSprite (m0bTcFront) and give each position to
// the entry. A draw a full entry sends the existing way (inFull) is the camera entry's (m0bTcToday).
static M0B_TC_CODE bool m0bTcRetainRow(Renderer* r, uint32_t row) {
    M0b* m = m0bState;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    if (inst == nullptr || 0 > inst->objectIndex || inst->objectIndex >= COMPOSE_MAX_OBJECTS) return false;
    return Compose_objectHasRow(&m->frame, m0bDrawnAs(m, vm, inst), row);
}
static M0B_TC_CODE void m0bTcRetainSprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang,
                                          uint32_t color, float alpha) {
    M0bTc* t = m0bTc;
    if (t->inFull != 0 || !m0bTcRetainRow(r, m0bState->retainRow)) {
        m0bTcDrawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
        return;
    }
    if (!m0bTcCounted(t, r)) { // (a surface's draw: as the game asked, as m0bTcOpen's)
        BS_IN->drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
        return;
    }
    t->n.retainSprites++;
    CtrDrawpath_twocamClose(r);
    m0bTcFullBegin(t, nullptr);
    t->full.drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
    m0bTcFullEnd(t);
}
static M0B_TC_CODE void m0bTcRetainRect(Renderer* r, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    M0bTc* t = m0bTc;
    M0b* m = m0bState;
    uint32_t phase = m0bRuleRetainPhase(&m->retain);
    if (t->inFull != 0 || (phase != M0B_RETAIN_KEPT && phase != M0B_RETAIN_ARMED) || !m0bTcRetainRow(r, m->retainFill)) {
        m0bTcDrawRectangle(r, x1, y1, x2, y2, color, alpha, outline);
        return;
    }
    if (!m0bTcCounted(t, r)) {
        BS_IN->drawRectangle(r, x1, y1, x2, y2, color, alpha, outline);
        return;
    }
    t->n.retainFills++;
    CtrDrawpath_twocamClose(r);
    m0bTcFullBegin(t, nullptr);
    t->full.drawRectangle(r, x1, y1, x2, y2, color, alpha, outline);
    m0bTcFullEnd(t);
}
static M0B_TC_CODE void m0bTcDrawLine(Renderer* r, float x1, float y1, float x2, float y2, float width, uint32_t color, float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_PRIMITIVE, -1, BS_IN->drawLine(r, x1, y1, x2, y2, width, color, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, M0B_LINE(width), M0B_LINE(width), x1, y1, x2, y2);
    q.ends = m0bTcLineEnds(r, x1, y1, x2, y2, width, true);
    M0B_TC_GO(q, alpha, BS_IN->drawLine(r, x1, y1, x2, y2, width, color, a_), m0bTc->full.drawLine(r, x1, y1, x2, y2, width, color, alpha));
}
static M0B_TC_CODE void m0bTcDrawLineColor(Renderer* r, float x1, float y1, float x2, float y2, float width, uint32_t c1, uint32_t c2, float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_PRIMITIVE, -1, BS_IN->drawLineColor(r, x1, y1, x2, y2, width, c1, c2, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, M0B_LINE(width), M0B_LINE(width), x1, y1, x2, y2);
    q.ends = m0bTcLineEnds(r, x1, y1, x2, y2, width, false);
    M0B_TC_GO(q, alpha, BS_IN->drawLineColor(r, x1, y1, x2, y2, width, c1, c2, a_), m0bTc->full.drawLineColor(r, x1, y1, x2, y2, width, c1, c2, alpha));
}
static M0B_TC_CODE void m0bTcDrawTriangle(Renderer* r, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t c1, uint32_t c2, uint32_t c3,
                                          float alpha, bool outline) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_PRIMITIVE, -1, BS_IN->drawTriangle(r, x1, y1, x2, y2, x3, y3, c1, c2, c3, a_, outline))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, x1, y1, alpha, 1);
    M0B_TC_QUAD(q, outline ? 1.0f : 0.0f, outline ? 2.0f : 1.0f, x1, y1, x2, y2, x3, y3, x3, y3);
    M0B_TC_GO(q, alpha, BS_IN->drawTriangle(r, x1, y1, x2, y2, x3, y3, c1, c2, c3, a_, outline),
              m0bTc->full.drawTriangle(r, x1, y1, x2, y2, x3, y3, c1, c2, c3, alpha, outline));
}
static M0B_TC_CODE void m0bTcDrawTriangleFan(Renderer* r, float cx, float cy, const float* xs, const float* ys, int32_t count, uint32_t cc, uint32_t ec,
                                             float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_PRIMITIVE, -1, BS_IN->drawTriangleFan(r, cx, cy, xs, ys, count, cc, ec, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, cx, cy, alpha, 1);
    q.kind = M0B_TC_G_POINTS, q.bk = COMPOSE_BOUNDS_ACTUAL, q.near = 0.0f, q.far = 1.0f, q.p0 = xs, q.p1 = ys, q.c0 = count, q.c1 = 1, q.grow = 1;
    M0B_TC_GO(q, alpha, BS_IN->drawTriangleFan(r, cx, cy, xs, ys, count, cc, ec, a_), m0bTc->full.drawTriangleFan(r, cx, cy, xs, ys, count, cc, ec, alpha));
}
static M0B_TC_CODE void m0bTcDrawLines(Renderer* r, const float* xy, int32_t count, float width, uint32_t color, float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_PRIMITIVE, -1, BS_IN->drawLines(r, xy, count, width, color, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, 0.0f, 0.0f, alpha, 1);
    q.kind = M0B_TC_G_POINTS, q.bk = COMPOSE_BOUNDS_ACTUAL, q.near = q.far = M0B_LINE(width), q.p0 = xy, q.p1 = xy + 1, q.c0 = count, q.c1 = 2;
    M0B_TC_GO(q, alpha, BS_IN->drawLines(r, xy, count, width, color, a_), m0bTc->full.drawLines(r, xy, count, width, color, alpha));
}
static M0B_TC_CODE void m0bTcDrawText(Renderer* r, const char* text, float x, float y, float xs, float ys, float ang, float sep) {
    if (bsTapBoxText(r, text, y)) return;
    M0B_TC_LEAN(r, 1.0f, COMPOSE_CALL_TEXT, -1, BS_IN->drawText(r, text, x, y, xs, ys, ang, sep))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TEXT, -1, x, y, 1.0f, 0);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_FIRST_CORNER, 0.0f, 0.0f, x, y, x, y);
    q.p0 = text, q.g[4] = ys, q.g[5] = ang, q.g[6] = sep; // (m0bDrawText's m0bTxt: its rows are the ink)
    M0B_TC_GO(q, 1.0f, BS_IN->drawText(r, text, x, y, xs, ys, ang, sep), m0bTc->full.drawText(r, text, x, y, xs, ys, ang, sep));
}
static M0B_TC_CODE void m0bTcDrawTextColor(Renderer* r, const char* text, float x, float y, float xs, float ys, float ang, int32_t c1, int32_t c2,
                                           int32_t c3, int32_t c4, float alpha, float sep) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_TEXT, -1, BS_IN->drawTextColor(r, text, x, y, xs, ys, ang, c1, c2, c3, c4, a_, sep))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TEXT, -1, x, y, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_FIRST_CORNER, 0.0f, 0.0f, x, y, x, y);
    q.p0 = text, q.g[4] = ys, q.g[5] = ang, q.g[6] = sep; // (m0bDrawTextColor's; drawTextUI's entry keeps none)
    M0B_TC_GO(q, alpha, BS_IN->drawTextColor(r, text, x, y, xs, ys, ang, c1, c2, c3, c4, a_, sep),
              m0bTc->full.drawTextColor(r, text, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, sep));
}
static M0B_TC_CODE void m0bTcDrawTextUI(Renderer* r, const char* text, float x, float y, float xs, float ys, float ang, int32_t c1, int32_t c2,
                                        int32_t c3, int32_t c4, float alpha, float sep) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_TEXT, -1, BS_IN->drawTextUI(r, text, x, y, xs, ys, ang, c1, c2, c3, c4, a_, sep))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TEXT, -1, x, y, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_FIRST_CORNER, 0.0f, 0.0f, x, y, x, y);
    M0B_TC_GO(q, alpha, BS_IN->drawTextUI(r, text, x, y, xs, ys, ang, c1, c2, c3, c4, a_, sep),
              m0bTc->full.drawTextUI(r, text, x, y, xs, ys, ang, c1, c2, c3, c4, alpha, sep));
}
static M0B_TC_CODE void m0bTcPrimitiveEnd(Renderer* r) {
    M0B_TC_LEAN(r, 1.0f, COMPOSE_CALL_PRIMITIVE, -1, BS_IN->primitiveEnd(r))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, 0.0f, 0.0f, 1.0f, 0);
    q.once = 1;
    q.kind = M0B_TC_G_PRIM, q.bk = COMPOSE_BOUNDS_ACTUAL, q.near = q.far = 1.0f;
    M0B_TC_GO(q, 1.0f, BS_IN->primitiveEnd(r), m0bTc->full.primitiveEnd(r));
}
static M0B_TC_CODE void m0bTcDrawVertexBuffer(Renderer* r, VertexBuffer* buffer, int32_t primitive, int32_t texture, int32_t offset, int32_t count) {
    M0B_TC_LEAN(r, 1.0f, COMPOSE_CALL_PRIMITIVE, -1, BS_IN->drawVertexBuffer(r, buffer, primitive, texture, offset, count))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_PRIMITIVE, -1, 0.0f, 0.0f, 1.0f, 0);
    q.kind = M0B_TC_G_BUFFER, q.bk = COMPOSE_BOUNDS_ACTUAL, q.near = q.far = 1.0f, q.p0 = buffer, q.c0 = offset, q.c1 = count;
    M0B_TC_GO(q, 1.0f, BS_IN->drawVertexBuffer(r, buffer, primitive, texture, offset, count),
              m0bTc->full.drawVertexBuffer(r, buffer, primitive, texture, offset, count));
}
static M0B_TC_CODE void m0bTcClearScreen(Renderer* r, uint32_t color, float alpha) {
    M0bTc* t = m0bTc;
    CtrDrawpath_twocamClose(r);
    t->seq++;
    t->n.clears++;
    // The existing clear itself (legacy Split's, t->legacy), never M0B_T: in a camera frame that is this table, so the
    // clear would call itself forever (a hang at the first camera frame of every compose_twocam=1 run).
    t->legacy.clearScreen(r, color, alpha);
}
static M0B_TC_CODE void m0bTcDrawTile(Renderer* r, RoomTile* tile, float ox, float oy) {
    float tx = (float) tile->x + ox, ty = (float) tile->y + oy;
    M0B_TC_LEAN(r, 1.0f, COMPOSE_CALL_SPRITE, -1, BS_IN->drawTile(r, tile, ox, oy))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, -1, tx, ty, 1.0f, 0);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, 0.0f, 0.0f, tx, ty, tx + (float) tile->width * tile->scaleX, ty + (float) tile->height * tile->scaleY);
    M0B_TC_GO(q, 1.0f, BS_IN->drawTile(r, tile, ox, oy), m0bTc->full.drawTile(r, tile, ox, oy));
}
static M0B_TC_CODE void m0bTcDrawSpriteTiled(Renderer* r, int32_t tpag, float ox, float oy, float x, float y, float xs, float ys, bool tileX, bool tileY,
                                             float roomW, float roomH, uint32_t color, float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_TILED, tpag, BS_IN->drawSpriteTiled(r, tpag, ox, oy, x, y, xs, ys, tileX, tileY, roomW, roomH, color, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TILED, tpag, x, y, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_TILED_PROXY, 0.0f, 0.0f, 0.0f, 0.0f, roomW, roomH);
    M0B_TC_GO(q, alpha, BS_IN->drawSpriteTiled(r, tpag, ox, oy, x, y, xs, ys, tileX, tileY, roomW, roomH, color, a_),
              m0bTc->full.drawSpriteTiled(r, tpag, ox, oy, x, y, xs, ys, tileX, tileY, roomW, roomH, color, alpha));
}
static M0B_TC_CODE void m0bTcDrawSurface(Renderer* r, int32_t id, int32_t sl, int32_t st, int32_t sw, int32_t sh, float x, float y, float xs, float ys,
                                         float ang, uint32_t color, float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_SURFACE, -1, BS_IN->drawSurface(r, id, sl, st, sw, sh, x, y, xs, ys, ang, color, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SURFACE, -1, x, y, alpha, 1);
    M0B_TC_BOX(q, M0B_SURFACE(ang, sw, sh), 0.0f, 0.0f, x, y, x + (float) sw * xs, y + (float) sh * ys);
    M0B_TC_GO(q, alpha, BS_IN->drawSurface(r, id, sl, st, sw, sh, x, y, xs, ys, ang, color, a_),
              m0bTc->full.drawSurface(r, id, sl, st, sw, sh, x, y, xs, ys, ang, color, alpha));
}
static M0B_TC_CODE void m0bTcDrawSurfaceColor(Renderer* r, int32_t id, int32_t sl, int32_t st, int32_t sw, int32_t sh, float x, float y, float xs,
                                              float ys, float ang, uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4, float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_SURFACE, -1, BS_IN->drawSurfaceColor(r, id, sl, st, sw, sh, x, y, xs, ys, ang, c1, c2, c3, c4, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SURFACE, -1, x, y, alpha, 1);
    M0B_TC_BOX(q, M0B_SURFACE(ang, sw, sh), 0.0f, 0.0f, x, y, x + (float) sw * xs, y + (float) sh * ys);
    M0B_TC_GO(q, alpha, BS_IN->drawSurfaceColor(r, id, sl, st, sw, sh, x, y, xs, ys, ang, c1, c2, c3, c4, a_),
              m0bTc->full.drawSurfaceColor(r, id, sl, st, sw, sh, x, y, xs, ys, ang, c1, c2, c3, c4, alpha));
}
static M0B_TC_CODE void m0bTcDrawSurfaceTiled(Renderer* r, int32_t id, float x, float y, float xs, float ys, float roomW, float roomH, uint32_t color,
                                              float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_TILED, -1, BS_IN->drawSurfaceTiled(r, id, x, y, xs, ys, roomW, roomH, color, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TILED, -1, x, y, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_TILED_PROXY, 0.0f, 0.0f, 0.0f, 0.0f, roomW, roomH);
    M0B_TC_GO(q, alpha, BS_IN->drawSurfaceTiled(r, id, x, y, xs, ys, roomW, roomH, color, a_),
              m0bTc->full.drawSurfaceTiled(r, id, x, y, xs, ys, roomW, roomH, color, alpha));
}
static M0B_TC_CODE void m0bTcDrawTiledPart(Renderer* r, int32_t tpag, int32_t sx, int32_t sy, int32_t sw, int32_t sh, float dx, float dy, float dw,
                                           float dh, uint32_t color, float alpha) {
    M0B_TC_LEAN(r, alpha, COMPOSE_CALL_TILED, tpag, BS_IN->drawTiledPart(r, tpag, sx, sy, sw, sh, dx, dy, dw, dh, color, a_))
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_TILED, tpag, dx, dy, alpha, 1);
    M0B_TC_BOX(q, COMPOSE_BOUNDS_ACTUAL, 0.0f, 0.0f, dx, dy, dx + dw, dy + dh);
    M0B_TC_GO(q, alpha, BS_IN->drawTiledPart(r, tpag, sx, sy, sw, sh, dx, dy, dw, dh, color, a_),
              m0bTc->full.drawTiledPart(r, tpag, sx, sy, sw, sh, dx, dy, dw, dh, color, alpha));
}

// ---[ The runner's plain runs and the strips front ]---
// The cameras a run position draws through with the renderer's run call, or 0: it goes the full way (the sprite
// entry above asks its answer). Without a draw hook, the frame's cameras; with one, the position's answer when it is
// the cameras as they are. The position is its drawable's instance (`inst`), never vm->currentInstance. Asked ahead
// of the draw (S1): *place is the answer's placement (0xFF none), which the caller credits once the position is drawn.
static M0B_TC_CODE uint8_t m0bTcRunMask(M0bTc* t, Renderer* renderer, const Instance* inst, int32_t tpag, const float* f, float x, float y,
                                        uint8_t* place) {
    *place = 0xFFu;
    if (__builtin_expect(t->pair.drawHookOn == 0, 1)) return t->mask;
    M0bTcDraw q = M0B_TC_Q(renderer, COMPOSE_CALL_SPRITE, tpag, x, y, 1.0f, 1);
    q.inst = inst;
    q.ahead = 1;
    q.kind = 1, q.g[0] = f[0], q.g[1] = f[1], q.g[2] = f[2], q.g[3] = f[3], q.g[4] = f[4];
    const TwoCamDrawAnswer* a = TwoCam_askDraw(&t->pair, m0bTcSite, &q, &t->answer);
    t->n.answered++;
    uint8_t mask = a->mask;
    bool plain = a->route == 0 && (a->fill | a->moved | a->clipped) == 0 && (mask & ~t->mask) == 0 && mask != 0;
    for (uint32_t i = 0; plain && TWOCAM_MAX > i; i++)
        if ((mask >> i & 1u) != 0 && (a->alpha[i] != 255u || a->extend[i] != COMPOSE_EXTEND_NONE)) plain = false;
    if (!plain) return 0;
    t->n.plain++;
    *place = a->reserved2[1];
    return mask;
}
// Whether the camera entries are in front of the renderer this frame (a held frame's record puts m0bh there).
static inline __attribute__((always_inline)) bool m0bTcFront(Renderer* renderer, const Bs* bs) {
    return bs != nullptr && renderer != nullptr && renderer == bs->renderer && BS_FRONT_IS(renderer, &bs->outer) &&
           bs->outer.drawSprite == M0B_TC_SPRITE_ENTRY;
}
#ifdef CTRPORT_DRAWCHECK
// A run position's records: as an entry's camera draw (its begin before the renderer's call, its end after).
static M0B_TC_CODE void m0bTcRunCheck(M0bTc* t, Renderer* renderer, const Instance* inst, int32_t tpag, const float* f, float x, float y, uint8_t mask,
                                      bool end) {
    M0bTcDraw q = M0B_TC_Q(renderer, COMPOSE_CALL_SPRITE, tpag, x, y, 1.0f, 1);
    q.inst = inst;
    q.kind = 1, q.g[0] = f[0], q.g[1] = f[1], q.g[2] = f[2], q.g[3] = f[3], q.g[4] = f[4];
    q.n = (uint8_t) m0bTcCameraPieces(t, mask, &q);
    if (end) {
        CtrDrawpath_twocamCheckEnd(renderer, q.piece, q.n);
        return;
    }
    t->seq++;
    CtrPlaceDraw c;
    m0bTcDrawOf(t, &q, &c);
    t->seq--;
    CtrDrawpath_twocamCheckBegin(renderer, &c, q.piece);
}
#define M0B_TC_RUN_CHECK(t, renderer, inst, tpag, f, x, y, mask, end) m0bTcRunCheck((t), (renderer), (inst), (tpag), (f), (x), (y), (mask), (end))
#else
#define M0B_TC_RUN_CHECK(t, renderer, inst, tpag, f, x, y, mask, end) ((void) 0)
#endif

// Hunt #4 H3: fast-table + moved/clipped run answer (reuses H2 cache + rule/latch caches, survives moved/clipped placements via custom sets).
typedef struct {
    uint8_t kind;    // 0: cannot run (full drawSprite); 1: plain camera mask; 2: custom moved/clipped set
    uint8_t mask;    // kind 1: camera mask; kind 2: slot mask for m0bTcCam
    uint8_t place;   // 0..31 if known, 0xFF else
    uint8_t keep;    // bit 0: hom plain/landed; bit 1: needsLanded; bit 2: credit seenAdd[place] when drawn (a cache hit, or an
                     // ask ahead with a placement: S1); bit 3: hom unlanded; bit 4: hom INSTANCE_ROW
    uint8_t ruleBr;  // bit 4: INSTANCE_ROW branch (0 or 1)
    uint8_t customN; // kind 2: 1..TWOCAM_MAX
    float ruleLine0; // bit 4: INSTANCE_ROW line0
    TwoCamCamera custom[TWOCAM_MAX];
    // A CALL_BOUNDS rule this answer was asked of (m0bTcLookupCore's need 3, kind 2; m0bTcRunAskCb asks it again),
    // with the object it was looked up as and the fast tables' writes and generation then; else cb null.
    const M0bTcRuleCache* cb;
    uint32_t cbStores, cbGen;
    uint16_t cbObj;
} M0bTcRunRes;

M0B_TC_ASIDE static inline bool m0bTcRunSame(const M0bTcRunRes* a, const M0bTcRunRes* b) {
    if (a->kind != b->kind) return false;
    if (a->kind == 1) return a->mask == b->mask;
    return a->customN == b->customN && memcmp(a->custom, b->custom, a->customN * sizeof(TwoCamCamera)) == 0;
}
// A run position's answer from a fast hit (m0bTcRunAskH3's, and lever A's m0bTcRunAskCb: the same counts and fields).
M0B_TC_ASIDE static inline void m0bTcRunGot(M0bTc* t, const M0bTcFastHit* hit, M0bTcRunRes* out) {
    t->n.answered++;
    t->n.plain++;
    t->n.batchHits++;
    if (hit->hitKind == 3 || hit->hitKind == 4) t->n.batchRuleHits++;
    else if (hit->hitKind == 6) t->n.batchUnlandHits++;
    out->kind = 1;
    out->mask = hit->mask;
    out->place = hit->place;
    out->keep = (uint8_t) (4u | (hit->keepMode == 1 ? 1u
                                 : hit->keepMode == 2 ? 3u
                                 : hit->keepMode == 8 ? 8u
                                 : hit->keepMode == 16 ? 16u
                                 : hit->keepMode == 32 ? 32u
                                 : hit->keepMode == 48 ? 48u
                                 : 0u));
    if ((hit->keepMode == 16 || hit->keepMode == 48) && hit->rule != nullptr) {
        out->ruleBr = hit->ruleBr;
        out->ruleLine0 = hit->rule->line0;
    }
}

static M0B_TC_CODE void m0bTcRunAskH3(M0bTc* t, Renderer* renderer, const Instance* inst, int32_t tpag, const float* f, float x, float y,
                                      M0bTcRunRes* out) {
    out->kind = 0;
    out->mask = 0;
    out->place = 0xFFu;
    out->keep = 0;
    out->ruleBr = 0;
    out->customN = 0;
    out->ruleLine0 = 0.0f;
    out->cb = nullptr;
    if (__builtin_expect(t->pair.drawHookOn == 0, 0)) {
        out->kind = 1;
        out->mask = t->mask;
        return;
    }
    const M0b* m = m0bState;
    const VMContext* vm = renderer->runner->vmContext;
    M0bTcFastHit hit;
    uint8_t need = 0, uplace = 0;
    uint16_t obj = 0;
    uint32_t oc = 0, key = 0;
    const M0bTcRuleCache* cbRule = nullptr;
    bool got = m0bTcLookupCore(t, m, vm, inst, COMPOSE_CALL_SPRITE, tpag, false, &hit, &need, &obj, &oc, &key, &uplace, &cbRule);
    if (!got && need == 1) {
        const M0bTcLatchCache* lc = &t->latchCache[uplace];
        const M0bTcRowTest q = { nullptr, nullptr, nullptr, -1.0e30f, lc->landY };
        if (lc->gen == t->cacheGen && lc->ok != 0 && !m0bTcExcTracked(m, obj) &&
            m0bTcSpriteRows(t, renderer, m, tpag, x, y, f[0], f[1], f[2], f[3], f[4], 1.0f, &t->n.boxUnknown, &q)) { // (alpha: this ask's own)
            hit.mask = lc->unlandedMask;
            hit.place = uplace;
            hit.hitKind = 6;
            hit.keepMode = 8;
            got = true;
        }
    } else if (!got && need == 3 && cbRule != nullptr) {
        const M0bTcRowTest q = { cbRule, inst, &hit, 0.0f, 0.0f };
        if (m0bTcSpriteRows(t, renderer, m, tpag, x, y, f[0], f[1], f[2], f[3], f[4], 1.0f, &t->n.boxUnknown, &q)) {
            got = true;
            if (cbRule->kind == 2u) { // (the rule a later position of the batch may be asked by its bounds alone)
                out->cb = cbRule;
                out->cbStores = t->stores;
                out->cbGen = t->cacheGen;
                out->cbObj = obj;
            }
        }
    } else if (!got && (need == 4 || need == 5)) {
        // (5, a stay keep: the same row, its origin's row first: a position at or above it is asked at once, as before;
        // the helix ramp's boxes)
        const M0bTcRowTest q = { nullptr, nullptr, nullptr, m->frame.viewY + 2.5f * m->frame.cy, 1.0e30f };
        if ((need == 4 || y > q.lo) && m0bTcSpriteRows(t, renderer, m, tpag, x, y, f[0], f[1], f[2], f[3], f[4], 1.0f, &t->n.boxUnknown, &q))
            got = true;
    }
    if (got) {
        m0bTcRunGot(t, &hit, out);
        return;
    }
    if (t->lastCustom.gen == t->cacheGen && t->lastCustom.customN != 0 && need != 0xFFu && oc == t->lastCustom.objCall) {
        bool ok = (t->lastCustom.flags & 1u) != 0 || m0bTcFastKey(m, m0bTcEventOf(vm), COMPOSE_CALL_SPRITE, tpag) == t->lastCustom.key;
        if (ok && ((t->lastCustom.flags & 2u) == 0 || (inst != nullptr && CtrM0b_landed(inst)))) {
            t->n.answered++;
            t->n.pieced++;
            t->n.batchHits++;
            out->kind = 2;
            out->mask = t->lastCustom.mask;
            out->place = t->lastCustom.place;
            out->keep = (uint8_t) (1u | ((t->lastCustom.flags & 2u) ? 2u : 0u) | 4u);
            out->customN = t->lastCustom.customN;
            memcpy(out->custom, t->lastCustom.custom, out->customN * sizeof(TwoCamCamera));
            return;
        }
    }
    m0bTcDecline(t, need); // (a guard not proved and no custom set: the run's position is asked)
    M0bTcDraw q = M0B_TC_Q(renderer, COMPOSE_CALL_SPRITE, tpag, x, y, 1.0f, 1);
    q.inst = inst;
    q.ahead = 1;
    q.kind = 1, q.g[0] = f[0], q.g[1] = f[1], q.g[2] = f[2], q.g[3] = f[3], q.g[4] = f[4];
    const TwoCamDrawAnswer* a = TwoCam_askDraw(&t->pair, m0bTcSite, &q, &t->answer);
    t->n.answered++;
    uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    uint8_t amask = (uint8_t) (a->mask & ((1u << cams) - 1u));
    if (a->route != 0 || q.excFault != 0 || q.excE != nullptr || (a->fill & amask) != 0 || amask == 0) return;
    for (uint32_t i = 0; cams > i; i++) {
        if ((amask >> i & 1u) != 0 && (a->alpha[i] != 255u || a->extend[i] != COMPOSE_EXTEND_NONE)) return;
    }
    uint8_t keepFlag = (a->reserved2[0] & TWOCAM_KEEP_STAY) != 0 && m0bTcExcTracked(m, t->lastSite.object) ? 0u : a->reserved2[0]; // (as m0bTcAnswer's)
    uint8_t aplace = a->reserved2[1];
    bool isUnland = (keepFlag & TWOCAM_KEEP_UNLANDED) != 0;
    bool isLanded = !isUnland && (keepFlag & 3u) == TWOCAM_KEEP_LANDED;
    if (isUnland || isLanded) m0bTcLatchStore(t, &t->lastSite, keepFlag, aplace);
    uint8_t keepBits = aplace < COMPOSE_MAX_PLACEMENTS ? 4u : 0u; // (S1: the ask counted nothing; the draw credits it)
    if (aplace < COMPOSE_MAX_PLACEMENTS) {
        // (no scan bit for a margin-qualified answer: another site may have warmed the latch slot, and the scan never
        // tests a later sprite's margin, u1rev finding 2; nor for a stay keep: each position asks its own guard here)
        if (isUnland && (keepFlag & TWOCAM_KEEP_MARGIN) == 0 && t->latchCache[aplace].gen == t->cacheGen &&
            t->latchCache[aplace].ok != 0)
            keepBits |= 8u;
        else if (isLanded && (keepFlag & TWOCAM_KEEP_MARGIN) == 0) keepBits |= 3u;
        else if ((keepFlag & 3u) == TWOCAM_KEEP_SITE && (keepFlag & TWOCAM_KEEP_STAY) == 0) keepBits |= (keepFlag & TWOCAM_KEEP_MARGIN) != 0 ? 32u : 1u;
    }
    if (((a->moved | a->clipped) & amask) == 0 && (amask & t->mask) == amask) {
        t->n.plain++;
        if ((keepFlag & 3u) == TWOCAM_KEEP_SITE) m0bTcCacheStore(t, &t->lastSite, amask, keepFlag, aplace);
        else if (keepFlag == 0) m0bTcRuleTryStore(t, &t->lastSite);
        out->kind = 1;
        out->mask = amask;
        out->place = aplace;
        out->keep = keepBits;
        return;
    }
#ifndef CTRPORT_DRAWCHECK
    uint32_t cn = 0, pm = 0;
    for (uint32_t i = 0; cams > i; i++) {
        if ((amask >> i & 1u) == 0) continue;
        const TwoCamCamera* c = &t->pair.cam[i];
        if (!c->on && ((a->moved & a->clipped) >> i & 1u) == 0) continue;
        bool mv = (a->moved >> i & 1u) != 0, cl = (a->clipped >> i & 1u) != 0;
        TwoCamCamera* dst = &out->custom[cn++];
        dst->on = 1;
        dst->panel = mv ? a->panel[i] : c->panel;
        dst->dx = mv ? a->dx[i] : c->dx;
        dst->dy = mv ? a->dy[i] : c->dy;
        memcpy(dst->clip, cl ? a->clip[i] : c->clip, sizeof(dst->clip));
        pm |= 1u << i;
    }
    if (cn == 0) return;
    t->n.pieced++;
    out->kind = 2;
    out->mask = (uint8_t) pm;
    out->place = aplace;
    out->keep = (uint8_t) (keepBits & 7u);
    out->customN = (uint8_t) cn;
    // (a margin-qualified set is not kept: the hit below reuses it at another position without its margin; u1rev
    // finding 1, the player heart in Sans's fight: Bottom at y 50, Top by the margin at y -32)
    if ((keepFlag & 3u) != 0 && !isUnland && (keepFlag & TWOCAM_KEEP_MARGIN) == 0 && aplace < COMPOSE_MAX_PLACEMENTS) {
        t->lastCustom.gen = t->cacheGen;
        t->lastCustom.objCall = m0bTcObjCall(t->lastSite.object, t->lastSite.event, t->lastSite.call);
        t->lastCustom.key = Compose_siteKey(&t->lastSite);
        t->lastCustom.flags = (uint8_t) (((keepFlag & TWOCAM_KEEP_OBJWIDE) ? 1u : 0u) | (isLanded ? 2u : 0u));
        t->lastCustom.place = aplace;
        t->lastCustom.mask = (uint8_t) pm;
        t->lastCustom.customN = (uint8_t) cn;
        memcpy(t->lastCustom.custom, out->custom, cn * sizeof(TwoCamCamera));
    }
#endif
}
// The batch reuse: m0bTcRunAskH3 for a later position of a batch whose span
// head `head` was answered
// by a CALL_BOUNDS rule's bounds, without m0bTcLookupCore. Its lookup is proved to come to that rule: the position is
// looked up as the same object (m0bTcFastObj, as the lookup does it: sited and scoped objects refused there too), in the
// same event and call with the same item (one batch), so the same object, key and rule slots, and no fast table has
// been written nor its generation stepped since (`stores`, `cacheGen`), so the object and key slots still miss and the
// rule slot still holds the rule. Then the ask is the rule's on the position's own bounds (m0bTcSpriteRows, the
// full ask's box), as m0bTcRunAskH3 asks it. True: *out and the counts as m0bTcRunAskH3 gives them. False (not proved,
// no proved bounds, or the bounds settle no branch): nothing changed, the position is to be asked m0bTcRunAskH3's way.
static M0B_TC_CODE bool m0bTcRunAskCb(M0bTc* t, Renderer* renderer, const M0bTcRunRes* head, const Instance* inst, int32_t tpag, const float* f,
                                      float x, float y, M0bTcRunRes* out) {
    if (head->cb == nullptr || head->cbStores != t->stores || head->cbGen != t->cacheGen) return false;
    const M0b* m = m0bState;
    uint16_t obj;
    if (!m0bTcFastObj(m, renderer->runner->vmContext, inst, &obj) || obj != head->cbObj) return false;
    M0bTcFastHit hit;
    const M0bTcRowTest q = { head->cb, inst, &hit, 0.0f, 0.0f };
    if (!m0bTcSpriteRows(t, renderer, m, tpag, x, y, f[0], f[1], f[2], f[3], f[4], 1.0f, nullptr, &q)) return false;
    out->keep = 0;
    out->ruleBr = 0;
    out->customN = 0;
    out->ruleLine0 = 0.0f;
    m0bTcRunGot(t, &hit, out);
    out->cb = head->cb;
    out->cbStores = head->cbStores;
    out->cbGen = head->cbGen;
    out->cbObj = head->cbObj;
    return true;
}

// A batch span's credits (seenAdd, which TwoCam_seenHook gives U2's seating, and the scan's hit counts), charged only
// for the positions the renderer consumed (a batch can stop short and
// plainAt take one, and a span credited whole counted 3 drawn positions as 4). Runs of positions with one credit:
// place (0xFF none) and how the position was answered (its own ask, or the scan's branch).
enum { M0B_TC_OWE_ASK, M0B_TC_OWE_HOM, M0B_TC_OWE_MARGIN, M0B_TC_OWE_UNLAND, M0B_TC_OWE_ROW };
#define M0B_TC_OWE_RUNS 8u
typedef struct {
    uint32_t n;
    struct { uint32_t len; uint8_t place, how; } run[M0B_TC_OWE_RUNS];
} M0bTcOwe;
// k more positions owed (false: no room, the span ends before them).
M0B_TC_ASIDE static inline bool m0bTcOweAdd(M0bTcOwe* o, uint8_t place, uint8_t how, uint32_t k) {
    if (place >= COMPOSE_MAX_PLACEMENTS) place = 0xFFu;
    if (o->n != 0 && o->run[o->n - 1].place == place && o->run[o->n - 1].how == how) {
        o->run[o->n - 1].len += k;
        return true;
    }
    if (o->n == M0B_TC_OWE_RUNS) return false;
    o->run[o->n].len = k, o->run[o->n].place = place, o->run[o->n].how = how;
    o->n++;
    return true;
}
// Charges the span's positions [from, from + k): the ones drawn.
static M0B_TC_CODE void m0bTcOwePay(M0bTc* t, const M0bTcOwe* o, uint32_t from, uint32_t k, uint8_t kind) {
    for (uint32_t r = 0; o->n > r && k > 0; r++) {
        uint32_t len = o->run[r].len;
        if (from >= len) {
            from -= len;
            continue;
        }
        uint32_t c = len - from < k ? len - from : k;
        from = 0;
        k -= c;
        uint8_t how = o->run[r].how;
        if (how != M0B_TC_OWE_ASK) { // (an ask counts itself; the scan's answers are counted here)
            t->n.answered += c;
            if (how == M0B_TC_OWE_HOM && kind != 1) t->n.pieced += c;
            else t->n.plain += c;
            t->n.batchScanHits += c;
            if (how == M0B_TC_OWE_UNLAND) t->n.batchUnlandHits += c;
            else if (how == M0B_TC_OWE_ROW) t->n.batchRuleHits += c;
        }
        if (o->run[r].place != 0xFFu) {
            t->seenAdd[o->run[r].place] = (uint16_t) (t->seenAdd[o->run[r].place] + c);
            t->seenDirty = 1;
        }
    }
}

// A run position's ink as the route without cameras asks it (m0bRunAsk: m0bSpriteBox in the position's context, at
// its instance's alpha): 15 and the box in PC pixels when it is ACTUAL under a plain world, else none (that route
// gives the position to the sprite entry, whose box is then no ink either). Under the set of `mask` (or cams, n) the
// quick ink first (m0bTcQuickIn), where it settles the set's put.
static M0B_TC_CODE uint32_t m0bTcPosInk(M0bTc* t, Renderer* r, const Instance* inst, int32_t tpag, const float* f, float x, float y, float* pc,
                                        uint8_t mask, const TwoCamCamera* cams, uint32_t n) {
    const M0b* m = m0bState;
    if (M0B_TC_QUICK) {
        if (m != nullptr && m->composed && m0bMode == M0B_PLACED && m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m)) {
            if (m0bTcQuickIn(t, r, tpag, x, y, f, inst != nullptr ? (float) inst->imageAlpha : 1.0f, mask, cams, n, pc)) return 15;
        } else {
            t->n.quick[CTR_TCQ_NOTSPRITE]++;
        }
    }
    if (t->qmemo != nullptr) t->qmemo->live = 0; // (DrawPC's box is asked: the group's next quick ask starts over)
    VMContext* vm = r->runner->vmContext;
    Instance* was = vm->currentInstance;
    int32_t wasType = vm->currentEventType;
    if (inst != nullptr) {
        vm->currentInstance = (Instance*) inst;
        vm->currentEventType = EVENT_DRAW;
    }
    float b[4];
    uint32_t kind = m0bBoxKindOf(m0bSpriteBox(b, r, tpag, x, y, f[0], f[1], f[2], f[3], f[4], inst != nullptr ? (float) inst->imageAlpha : 1.0f));
    vm->currentInstance = was;
    vm->currentEventType = wasType;
    t->n.inkBoxes++;
    if (m == nullptr || kind != COMPOSE_BOUNDS_ACTUAL || b[0] > b[2] || !m0bFastPlain(r->gmlMatrices[MATRIX_WORLD].m)) return 0;
    const ComposeFrame* fr = &m->frame;
    pc[0] = (b[0] - fr->viewX) / fr->cx;
    pc[1] = (b[1] - fr->viewY) / fr->cy;
    pc[2] = (b[2] - fr->viewX) / fr->cx;
    pc[3] = (b[3] - fr->viewY) / fr->cy;
    return 15;
}
// A run's set: a custom one (cams, n: an H3 answer's) or the frame's cameras of `mask`, for a draw of ink `ink`.
static M0B_TC_CODE bool m0bTcRunOpen(Renderer* r, uint8_t mask, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* pc) {
    if (cams != nullptr) return CtrDrawpath_twocamUseCustom(r, cams, n, ink, pc);
    return ink != 0 ? CtrDrawpath_twocamUseInk(r, mask, ink, pc) : CtrDrawpath_twocamUse(r, mask);
}
// The set's dual cameras whose moved view holds ink 15 in pc (a custom set's, or the frame's cameras of `mask`).
static M0B_TC_CODE uint8_t m0bTcRunIn(Renderer* r, uint8_t mask, const TwoCamCamera* cams, uint32_t n, const float* pc) {
    if (cams != nullptr) return CtrDrawpath_twocamCustomIn(r, cams, n, 15, pc);
    return CtrDrawpath_twocamIn(r, mask, 15, pc);
}
// The object a run's position is drawn as (m0bRunJoinsDraw's site.object).
M0B_TC_ASIDE static inline uint32_t m0bTcRunObj(const Instance* inst) {
    return inst != nullptr ? m0bRuleSiteOf(inst->siteObject, (uint32_t) inst->objectIndex) : 0xFFFFFFFFu;
}
// Whether this batch's runs group by side (lever1's rule, CtrLever1_batch at the batch's start as m0bRunBatch's).
M0B_TC_ASIDE static inline bool m0bTcSided(Renderer* r) {
#if defined(CTRPORT_LEVER1)
    return CtrLever1_sided(r);
#else
    (void) r;
    return false;
#endif
}
// A run's group from position s, of the positions [s, e) one set draws, as the route without cameras brackets a run
// (m0bRunBatch): positions drawn as one object whose boxes are ink join, and the bracket's ink is their boxes' union;
// under lever1's side rule (`sided`), a group of a one-camera set holds the positions its dual camera holds alike (two
// pieces are never sided: CtrDrawpath_outOf). A position whose box is no ink is alone, with none. The group's end;
// *ink and pc its ink. Asked only of a set with a dual camera.
static M0B_TC_CODE int32_t m0bTcRunGroup(M0bTc* t, Renderer* r, uint8_t mask, const TwoCamCamera* cams, uint32_t n, bool sided, const float* xy,
                                         int32_t s, int32_t e, const int32_t* at, const Instance* one, const Drawable* list, int32_t tpag,
                                         const float* f, uint32_t* ink, float* pc) {
    const Instance* i0 = at != nullptr ? list[at[s]].instance : one;
    // One memo for the group's quick asks (CtrTcqMemo, ctr_twocam_quick.h): nothing is drawn between them.
    CtrTcqMemo memo;
    memo.live = 0;
    t->qmemo = &memo;
    t->n.inkDraws++;
    *ink = m0bTcPosInk(t, r, i0, tpag, f, xy[2 * s], xy[2 * s + 1], pc, mask, cams, n);
    if (*ink == 0) {
        t->qmemo = nullptr;
        return s + 1;
    }
    sided = sided && (cams != nullptr ? n == 1 : (mask & (mask - 1u)) == 0);
    uint8_t in0 = sided ? m0bTcRunIn(r, mask, cams, n, pc) : 0;
    uint32_t obj0 = m0bTcRunObj(i0);
    if (at != nullptr && m0bSitePerDraw(m0bState, obj0)) {
        t->qmemo = nullptr;
        return s + 1;
    }
    int32_t g = s + 1;
    for (; e > g; g++) {
        const Instance* ig = at != nullptr ? list[at[g]].instance : one;
        float q[4];
        if (m0bTcRunObj(ig) != obj0 || m0bTcPosInk(t, r, ig, tpag, f, xy[2 * g], xy[2 * g + 1], q, mask, cams, n) == 0) break;
        if (sided && m0bTcRunIn(r, mask, cams, n, q) != in0) break;
        pc[0] = q[0] < pc[0] ? q[0] : pc[0];
        pc[1] = q[1] < pc[1] ? q[1] : pc[1];
        pc[2] = q[2] > pc[2] ? q[2] : pc[2];
        pc[3] = q[3] > pc[3] ? q[3] : pc[3];
    }
    t->qmemo = nullptr;
    return g;
}
// Whether a run's set has a dual camera (its put depends on the draw's ink).
static M0B_TC_CODE bool m0bTcRunDual(M0bTc* t, Renderer* r, uint8_t mask, const TwoCamCamera* cams, uint32_t n) {
    return cams != nullptr ? CtrDrawpath_twocamCustomIn(r, cams, n, 15, m0bTcNever) != 0 : (m0bTcDual(t, r) & mask) != 0;
}
// One position's set (CtrM0b_runAt's), put by its ink where the set has a dual camera.
static M0B_TC_CODE bool m0bTcRunUse(M0bTc* t, Renderer* r, uint8_t mask, const TwoCamCamera* cams, uint32_t n, const Instance* inst, int32_t tpag,
                                    const float* f, float x, float y) {
    float pc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    uint32_t ink = 0;
    if (m0bTcRunDual(t, r, mask, cams, n)) {
        t->n.inkDraws++;
        ink = m0bTcPosInk(t, r, inst, tpag, f, x, y, pc, mask, cams, n);
    }
    return m0bTcRunOpen(r, mask, cams, n, ink, pc);
}

// CtrM0b_runAt's answer in a camera frame: 1 the full way, 2 drawn here.
static M0B_TC_CODE int32_t m0bTcRunAt(Renderer* renderer, float x, float y, float angleDeg, int32_t turned) {
#if defined(UTK_PLAIN_RUNS)
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    {
        int32_t nxr = nxTryRunAt(renderer, x, y, angleDeg, turned);
        if (nxr != -2) return nxr;
    }
#endif
    M0bTc* t = m0bTc;
    if (!m0bTcFront(renderer, bsState.bs) || !CtrRenderer_bsAppBound(renderer)) return 1;
    float f[5];
    int32_t tpag = CtrUtk_bsRunDraw11f(f);
    if (m0bNapstaDrawItem(m0bState, renderer, tpag) != tpag) return 1; // (the sprite entry swaps the ghost's item, as CtrM0b_runAt's)
    if (turned != 0) f[4] = angleDeg;
    const Instance* inst = renderer->runner->vmContext->currentInstance; // (the runner's own draw of one position: its instance is current)
    if (__builtin_expect(M0B_TC_H3 && t->pair.drawHookOn != 0, 0)) {
        M0bTcRunRes res;
        m0bTcRunAskH3(t, renderer, inst, tpag, f, x, y, &res);
        if (res.kind == 0) return 1;
        bool opened = m0bTcRunUse(t, renderer, res.mask, res.kind == 1 ? nullptr : res.custom, res.customN, inst, tpag, f, x, y);
        if (!opened) {
            t->n.h3Refused++;
            return 1;
        }
        M0B_TC_RUN_CHECK(t, renderer, inst, tpag, f, x, y, res.mask, false);
        bool drawn = turned != 0 ? __real_CtrUtk_turnedFast(renderer, x, y, angleDeg) : M0B_TC_PLAIN_AT(renderer, x, y);
        if (!drawn) return 1; // (nothing credited: the full way's draw credits itself)
        M0B_TC_RUN_CHECK(t, renderer, inst, tpag, f, x, y, res.mask, true);
        if (res.kind == 2) t->n.runCustom++;
        if ((res.keep & 4u) != 0 && res.place < COMPOSE_MAX_PLACEMENTS) {
            t->seenAdd[res.place]++;
            t->seenDirty = 1;
        }
        m0bTcCam(t, res.mask, 1);
        t->seq++;
        t->n.draws++;
        return 2;
    }
    uint8_t mplace;
    uint8_t mask = m0bTcRunMask(t, renderer, inst, tpag, f, x, y, &mplace);
    if (mask == 0 || !m0bTcRunUse(t, renderer, mask, nullptr, 0, inst, tpag, f, x, y)) return 1;
    M0B_TC_RUN_CHECK(t, renderer, inst, tpag, f, x, y, mask, false);
    bool drawn = turned != 0 ? __real_CtrUtk_turnedFast(renderer, x, y, angleDeg) : M0B_TC_PLAIN_AT(renderer, x, y);
    if (!drawn) return 1; // (a begin record without its end: the full draw's own records follow)
    M0B_TC_RUN_CHECK(t, renderer, inst, tpag, f, x, y, mask, true);
    if (mplace < COMPOSE_MAX_PLACEMENTS) { // (S1: the ask ahead counted nothing)
        t->seenAdd[mplace]++;
        t->seenDirty = 1;
    }
    m0bTcCam(t, mask, 1);
    t->seq++;
    t->n.draws++;
    return 2;
#else
    (void) renderer, (void) x, (void) y, (void) angleDeg, (void) turned;
    return 1;
#endif
}

// CtrM0b_batch's answer in a camera frame: the positions drawn here from the first (0: none, each the full way), or
// -1 for the wrapper's own way. Positions with the same cameras are one renderer batch (without a draw hook, the
// whole batch); a position the batch stops at is asked of plainAt in its drawable's context, and the batch goes on
// after it (m0bRunCall's loop). A position's instance is its drawable's (CtrUtk_batchAt), or in a swarm's batch the
// swarm's one draw instance (CtrUtk_batchInst, runner.c utswDrawSpan); never vm->currentInstance, null in a batch.
const struct Instance* CtrUtk_batchInst M0B_TC_BSS;
static M0B_TC_CODE int32_t m0bTcBatchH3(M0bTc* t, Renderer* renderer, const float* xy, int32_t n, const int32_t* at, const Instance* one,
                                        const Drawable* list, int32_t tpag, const float* f, VMContext* vm, bool sided) {
    const M0b* m = m0bState;
    int32_t i = 0;
    bool haveNext = false;
    int32_t nextIdx = -1;
    M0bTcRunRes cur, nextRes;
    while (n > i) {
        const Instance* inst0 = at != nullptr ? list[at[i]].instance : one;
        if (haveNext && nextIdx == i) {
            cur = nextRes;
            haveNext = false;
        } else {
            m0bTcRunAskH3(t, renderer, inst0, tpag, f, xy[2 * i], xy[2 * i + 1], &cur);
        }
        if (cur.kind == 0) break;
        M0bTcOwe owe;
        owe.n = 0;
        m0bTcOweAdd(&owe, (cur.keep & 4u) != 0 ? cur.place : 0xFFu, M0B_TC_OWE_ASK, 1);
        int32_t j = i + 1;
        if (n > j) {
            bool homOk = false, unlandHomOk = false, rowHomOk = false, rowMarginNeed = false, marginHomOk = false, scoped0 = false;
            int32_t own0 = -1;
            uint16_t siteObj0 = 0;
            // (each later sprite's rows: m0bTcSpriteRows, the full ask's box, never the first sprite's offsets)
            float unlandY = -1e9f, marginY = 1e9f;
            if ((cur.keep & (1u | 8u | 16u | 32u)) != 0 && at != nullptr && inst0 != nullptr && inst0->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst0->objectIndex) {
                uint32_t uown = (uint32_t) inst0->objectIndex;
                bool sited0 = (m->sited[uown / 32u] >> (uown % 32u) & 1u) != 0;
                scoped0 = m->creates && (m->scoped[uown / 32u] >> (uown % 32u) & 1u) != 0;
                if (!sited0 && (!scoped0 || inst0->siteAsked) && !m0bSitePerDraw(m, uown)) {
                    own0 = inst0->objectIndex;
                    siteObj0 = inst0->siteObject;
                    if ((cur.keep & 1u) != 0) {
                        homOk = true;
                    } else if ((cur.keep & (16u | 32u)) == 16u) {
                        rowHomOk = true;
                    } else if ((cur.keep & (8u | 32u)) != 0 && f[4] == 0.0f &&
                               m0bFastPlain(renderer->gmlMatrices[MATRIX_WORLD].m) && renderer->dataWin != nullptr && tpag >= 0 &&
                               (uint32_t) tpag < renderer->dataWin->tpag.count && !m0bFastOdd(f[0]) && !m0bFastOdd(f[1]) &&
                               !m0bFastOdd(f[2]) && !m0bFastOdd(f[3])) {
                        if ((cur.keep & 8u) != 0 && cur.place < COMPOSE_MAX_PLACEMENTS) {
                            uint16_t resolvedObj = (uint16_t) m0bRuleSiteOf(siteObj0, uown);
                            const M0bTcLatchCache* lc = &t->latchCache[cur.place];
                            if (lc->gen == t->cacheGen && lc->ok != 0 && !m0bTcExcTracked(m, resolvedObj)) {
                                unlandY = lc->landY;
                                unlandHomOk = true;
                            }
                        } else if ((cur.keep & 32u) != 0) {
                            marginY = m->frame.viewY + 2.5f * m->frame.cy;
                            if ((cur.keep & 16u) != 0) {
                                rowHomOk = true;
                                rowMarginNeed = true;
                            } else {
                                marginHomOk = true;
                            }
                        }
                    }
                }
            }
            if ((cur.keep & 1u) != 0 && at == nullptr && ((cur.keep & 2u) == 0 || (one != nullptr && CtrM0b_landed(one))) &&
                m0bTcOweAdd(&owe, cur.place, M0B_TC_OWE_HOM, (uint32_t) (n - j)))
                j = n;
            const M0bTcRowTest marginQ = { nullptr, nullptr, nullptr, marginY, 1.0e30f }, unlandQ = { nullptr, nullptr, nullptr, -1.0e30f, unlandY };
            while (n > j) {
                const Instance* instJ = at != nullptr ? list[at[j]].instance : one;
                if (homOk && instJ != nullptr && instJ->objectIndex == own0 && instJ->siteObject == siteObj0 &&
                    (!scoped0 || instJ->siteAsked) && ((cur.keep & 2u) == 0 || CtrM0b_landed(instJ))) {
                    if (!m0bTcOweAdd(&owe, cur.place, M0B_TC_OWE_HOM, 1)) break;
                    j++;
                    continue;
                }
                if (marginHomOk && instJ != nullptr && instJ->objectIndex == own0 && instJ->siteObject == siteObj0 &&
                    (!scoped0 || instJ->siteAsked) &&
                    m0bTcSpriteRows(t, renderer, m, tpag, xy[2 * j], xy[2 * j + 1], f[0], f[1], f[2], f[3], f[4], 1.0f, nullptr, &marginQ)) {
                    if (!m0bTcOweAdd(&owe, cur.place, M0B_TC_OWE_MARGIN, 1)) break;
                    j++;
                    continue;
                }
                if (unlandHomOk && instJ != nullptr && instJ->objectIndex == own0 && instJ->siteObject == siteObj0 &&
                    (!scoped0 || instJ->siteAsked) && !CtrM0b_landed(instJ) &&
                    m0bTcSpriteRows(t, renderer, m, tpag, xy[2 * j], xy[2 * j + 1], f[0], f[1], f[2], f[3], f[4], 1.0f, nullptr, &unlandQ)) {
                    if (!m0bTcOweAdd(&owe, cur.place, M0B_TC_OWE_UNLAND, 1)) break;
                    j++;
                    continue;
                }
                if (rowHomOk && instJ != nullptr && instJ->objectIndex == own0 && instJ->siteObject == siteObj0 &&
                    (!scoped0 || instJ->siteAsked) && (((float) instJ->y >= cur.ruleLine0 ? 0u : 1u) == cur.ruleBr) &&
                    (!rowMarginNeed ||
                     m0bTcSpriteRows(t, renderer, m, tpag, xy[2 * j], xy[2 * j + 1], f[0], f[1], f[2], f[3], f[4], 1.0f, nullptr, &marginQ))) {
                    if (!m0bTcOweAdd(&owe, cur.place, M0B_TC_OWE_ROW, 1)) break;
                    j++;
                    continue;
                }
                if (!m0bTcRunAskCb(t, renderer, &cur, instJ, tpag, f, xy[2 * j], xy[2 * j + 1], &nextRes))
                    m0bTcRunAskH3(t, renderer, instJ, tpag, f, xy[2 * j], xy[2 * j + 1], &nextRes);
                if (m0bTcRunSame(&cur, &nextRes)) {
                    if (!m0bTcOweAdd(&owe, (nextRes.keep & 4u) != 0 ? nextRes.place : 0xFFu, M0B_TC_OWE_ASK, 1)) {
                        haveNext = true; // (no room: the span ends before it, and the answer is the next span's)
                        nextIdx = j;
                        break;
                    }
                    j++;
                    continue;
                }
                if (nextRes.kind != 0) {
                    haveNext = true;
                    nextIdx = j;
                }
                break;
            }
        }
        // The span's groups, each under its set: where the set has a dual camera, as the route without cameras
        // brackets them (m0bTcRunGroup: the put its ink gives), else the whole span.
        const TwoCamCamera* cams = cur.kind == 1 ? nullptr : cur.custom;
        bool dual = m0bTcRunDual(t, renderer, cur.mask, cams, cur.customN);
        int32_t i0 = i;
        bool stop = false;
        while (j > i) {
            uint32_t ink = 0;
            float pc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            int32_t e = dual ? m0bTcRunGroup(t, renderer, cur.mask, cams, cur.customN, sided, xy, i, j, at, one, list, tpag, f, &ink, pc) : j;
            if (!m0bTcRunOpen(renderer, cur.mask, cams, cur.customN, ink, pc)) {
                t->n.h3Refused++;
                stop = true;
                break;
            }
            // (credits follow the draws: the positions the batch and plainAt took, each once)
#ifdef CTRPORT_DRAWCHECK
            int32_t drew = 0;
            for (int32_t k = i; e > k; k++) {
                const Instance* ik = at != nullptr ? list[at[k]].instance : one;
                M0B_TC_RUN_CHECK(t, renderer, ik, tpag, f, xy[2 * k], xy[2 * k + 1], cur.mask, false);
                if (M0B_TC_PLAIN_BATCH(renderer, &xy[2 * k], 1) != 1) break;
                M0B_TC_RUN_CHECK(t, renderer, ik, tpag, f, xy[2 * k], xy[2 * k + 1], cur.mask, true);
                t->seq++;
                drew++;
            }
#else
            int32_t drew = M0B_TC_PLAIN_BATCH(renderer, &xy[2 * i], e - i);
            t->seq += (uint32_t) (drew > 0 ? drew : 0);
#endif
            if (drew > 0) {
                m0bTcOwePay(t, &owe, (uint32_t) (i - i0), (uint32_t) drew, cur.kind);
                if (cur.kind == 2) t->n.batchCustom += (uint32_t) drew;
                m0bTcCam(t, cur.mask, (uint32_t) drew);
                t->n.draws += (uint32_t) drew;
                i += drew;
            }
            if (i >= e) continue;
            if (at == nullptr) {
                stop = true;
                break;
            }
            Instance* was = vm->currentInstance;
            int32_t wasType = vm->currentEventType;
            vm->currentInstance = list[at[i]].instance;
            vm->currentEventType = EVENT_DRAW;
            M0B_TC_RUN_CHECK(t, renderer, vm->currentInstance, tpag, f, xy[2 * i], xy[2 * i + 1], cur.mask, false);
            bool single = M0B_TC_PLAIN_AT(renderer, xy[2 * i], xy[2 * i + 1]);
            if (single) M0B_TC_RUN_CHECK(t, renderer, vm->currentInstance, tpag, f, xy[2 * i], xy[2 * i + 1], cur.mask, true);
            vm->currentInstance = was;
            vm->currentEventType = wasType;
            if (!single) {
                stop = true;
                break;
            }
            m0bTcOwePay(t, &owe, (uint32_t) (i - i0), 1, cur.kind);
            if (cur.kind == 2) t->n.batchCustom++;
            m0bTcCam(t, cur.mask, 1);
            t->seq++;
            t->n.draws++;
            i++;
            break; // (the run goes on from the next position, asked again)
        }
        if (stop) break;
    }
    return i;
}
static M0B_TC_CODE int32_t m0bTcBatchDraw(Renderer* renderer, const float* xy, int32_t n) {
#if defined(UTK_PLAIN_RUNS)
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    {
        int32_t nxr = nxTryBatch(renderer, xy, n);
        if (nxr != -2) return nxr;
    }
#endif
    M0bTc* t = m0bTc;
    const Bs* bs = bsState.bs;
    if (n <= 0 || bs == nullptr || renderer == nullptr || renderer != bs->renderer || !BS_FRONT_IS(renderer, &bs->outer)) return -1;
    if (bs->outer.drawSprite != M0B_TC_SPRITE_ENTRY) return 0; // a held frame's record: every position the full way
    if (!CtrRenderer_bsAppBound(renderer)) return -1;
    const int32_t* at = CtrUtk_batchAt;
    const Instance* one = CtrUtk_batchInst;
    const Drawable* list = renderer->runner->cachedDrawables;
    bool hook = t->pair.drawHookOn != 0;
    if (hook && at == nullptr && one == nullptr) return 0; // (no instance to ask with: each the full way)
    float f[5];
    int32_t tpag = CtrUtk_bsRunDraw11f(f);
    if (m0bNapstaItem(m0bState, M0B_NAPSTA_OBJECT, tpag) != tpag) return 0; // (the ghost's item: each position the sprite entry's)
    VMContext* vm = renderer->runner->vmContext;
    bool sided = m0bTcSided(renderer); // (lever1's rule for this batch, as m0bRunBatch asks it)
    if (__builtin_expect(hook && M0B_TC_H3, 0))
        return m0bTcBatchH3(t, renderer, xy, n, at, one, list, tpag, f, vm, sided);
    int32_t i = 0;
    while (n > i) {
        uint8_t pl;
        uint8_t mask = m0bTcRunMask(t, renderer, at != nullptr ? list[at[i]].instance : one, tpag, f, xy[2 * i], xy[2 * i + 1], &pl);
        if (mask == 0) break;
        // (S1: each asked position's placement, credited only for the positions drawn; a full table ends the span)
        M0bTcOwe owe;
        owe.n = 0;
        m0bTcOweAdd(&owe, pl, M0B_TC_OWE_ASK, 1);
        int32_t i0 = i;
        int32_t j = hook ? i + 1 : n;
        while (hook && n > j && m0bTcRunMask(t, renderer, at != nullptr ? list[at[j]].instance : one, tpag, f, xy[2 * j], xy[2 * j + 1], &pl) == mask &&
               m0bTcOweAdd(&owe, pl, M0B_TC_OWE_ASK, 1))
            j++;
        // The span's groups, each under its set (m0bTcBatchH3's).
        bool dual = (m0bTcDual(t, renderer) & mask) != 0;
        bool stop = false;
        while (j > i) {
            uint32_t ink = 0;
            float pc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            int32_t e = dual ? m0bTcRunGroup(t, renderer, mask, nullptr, 0, sided, xy, i, j, at, one, list, tpag, f, &ink, pc) : j;
            if (!m0bTcRunOpen(renderer, mask, nullptr, 0, ink, pc)) {
                stop = true;
                break;
            }
#ifdef CTRPORT_DRAWCHECK
            // The draw check sees each position as its own draw: one renderer call each (the set draws the same packets).
            int32_t drew = 0;
            for (int32_t k = i; e > k; k++) {
                const Instance* ik = at != nullptr ? list[at[k]].instance : one;
                M0B_TC_RUN_CHECK(t, renderer, ik, tpag, f, xy[2 * k], xy[2 * k + 1], mask, false);
                if (M0B_TC_PLAIN_BATCH(renderer, &xy[2 * k], 1) != 1) break;
                M0B_TC_RUN_CHECK(t, renderer, ik, tpag, f, xy[2 * k], xy[2 * k + 1], mask, true);
                t->seq++;
                drew++;
            }
#else
            int32_t drew = M0B_TC_PLAIN_BATCH(renderer, &xy[2 * i], e - i);
            t->seq += (uint32_t) (drew > 0 ? drew : 0);
#endif
            if (drew > 0) {
                m0bTcOwePay(t, &owe, (uint32_t) (i - i0), (uint32_t) drew, 1);
                m0bTcCam(t, mask, (uint32_t) drew); // (the camera counts follow the draws)
                t->n.draws += (uint32_t) drew;
                i += drew;
            }
            if (i >= e) continue;
            // The batch stopped by itself at i: that position alone, in its drawable's context, then on.
            if (at == nullptr) {
                stop = true;
                break;
            }
            Instance* was = vm->currentInstance;
            int32_t wasType = vm->currentEventType;
            vm->currentInstance = list[at[i]].instance;
            vm->currentEventType = EVENT_DRAW;
            M0B_TC_RUN_CHECK(t, renderer, vm->currentInstance, tpag, f, xy[2 * i], xy[2 * i + 1], mask, false);
            bool single = M0B_TC_PLAIN_AT(renderer, xy[2 * i], xy[2 * i + 1]);
            if (single) M0B_TC_RUN_CHECK(t, renderer, vm->currentInstance, tpag, f, xy[2 * i], xy[2 * i + 1], mask, true);
            vm->currentInstance = was;
            vm->currentEventType = wasType;
            if (!single) {
                stop = true;
                break;
            }
            m0bTcOwePay(t, &owe, (uint32_t) (i - i0), 1, 1);
            m0bTcCam(t, mask, 1);
            t->seq++;
            t->n.draws++;
            i++;
            break; // (the run goes on from the next position, asked again)
        }
        if (stop) break;
    }
    return i;
#else
    (void) renderer, (void) xy, (void) n;
    return -1;
#endif
}
// The runner's batch (utkRunBatch, CtrUtk_plainBatch) is its unbatched draws (utkRunDraw) made in one call, outside
// the context each of them gets. A run draws an object with no Draw event, which utkRunDraw draws under EVENT_DRAW, so
// the batch's asks and draws are made under EVENT_DRAW as well: a rule that names the Draw event answers a batched
// draw as it answers the same draw unbatched (hunt #17 claim 2: Asgore G100's batched fire answered OTHER and missed
// UT.G100.fire-stream). Only the event type: the subtype stays as it is, as utkRunDraw leaves it, and so does
// vm->currentInstance (null in a batch: each position asks with its own instance, m0bTcBatchDraw). The caller's type
// comes back on the one way out, whichever return the batch takes; the positions it hands back go to utkRunDraw.
static M0B_TC_CODE int32_t m0bTcBatch(Renderer* renderer, const float* xy, int32_t n) {
    VMContext* vm = renderer != nullptr ? renderer->runner->vmContext : nullptr;
    if (vm == nullptr) return m0bTcBatchDraw(renderer, xy, n);
    int32_t wasType = vm->currentEventType;
    vm->currentEventType = EVENT_DRAW;
    int32_t got = m0bTcBatchDraw(renderer, xy, n);
    vm->currentEventType = wasType;
    return got;
}

#if defined(CTRPORT_STRIPFRONT)
#ifndef CTRPORT_DRAWCHECK
bool CtrDrawpath_twocamStrips(Renderer* renderer, __typeof__(((RendererVtable*) 0)->drawSpritePart) entry, int32_t tpag,
                              const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha, uint32_t how, uint32_t* out);

// Old's G255 Split release gets fastrow bit 65536 as built. Elsewhere keep the lab arm (65536, optionally 8192 to check).
#if defined(CTRPORT_M0B_T1) && defined(CTRPORT_TARGET_O3DS)
#define M0B_TC_G255_RELEASE_FASTROW 65536u
#define M0B_TC_STRIP_ARM(t) ((t)->group == 255 ? (M0B_TC_G255_RELEASE_FASTROW >> 16 & 1u) : 0u)
#else
#define M0B_TC_STRIP_ARM(t) m0bTcL6b
#endif

#if defined(CTRPORT_TWOCAM) && !defined(CTRPORT_DRAWCHECK)
// The hook's cached answer already owns the set. Keep the base draw before its
// copies, then emit the next strip in order.
static M0B_TC_CODE bool m0bTcEmitHookStrips(M0bTc* t, Renderer* renderer, const M0bTcFastHit* hit, int32_t tpag,
                                           const CtrStripPart* parts, uint32_t n, uint32_t baseN, uint32_t color, float alpha) {
    if (!CtrDrawpath_twocamUse(renderer, hit->mask)) {
        t->n.stripReasons[M0B_TC_STRIP_SET]++;
        return false;
    }
    t->seq += baseN;
    t->n.draws += baseN;
    t->n.answered += baseN;
    t->n.plain += baseN;
    t->n.leanHits += baseN;
    if (hit->hitKind == 1) t->n.leanObjHits += baseN;
    else if (hit->hitKind == 2) t->n.leanKeyHits += baseN;
    else if (hit->hitKind == 3) t->n.leanRowHits += baseN;
    else if (hit->hitKind == 5) t->n.leanRefHits += baseN;
    t->seenAdd[hit->place] = (uint16_t) (t->seenAdd[hit->place] + baseN);
    t->seenDirty = 1;
    m0bTcCam(t, hit->mask, baseN);
    // Bit 2 in the drawpath's `how` enables hook-run L6b (including fractional alpha).
    if (CtrDrawpath_twocamStrips(renderer, BS_IN->drawSpritePart, tpag, parts, n, color, alpha, M0B_TC_STRIP_ARM(t) | 4u, t->n.l6b)) {
        t->n.stripRuns[0]++, t->n.stripN[0] += n;
    } else {
        t->n.stripRuns[1]++, t->n.stripN[1] += n;
        for (uint32_t j = 0; n > j; j++) {
            const CtrStripPart* q = &parts[j];
            BS_IN->drawSpritePart(renderer, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
        }
    }
    return true;
}

static M0B_TC_CODE uint32_t m0bTcReflectStrips(M0bTc* t, Renderer* renderer, M0bTcFastHit* hit, int32_t tpag,
                                             const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha) {
    const ComposeFrame* f = &m0bState->frame;
    const ComposeExtendView view = { f->viewY, f->cy };
    uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    ComposeExtendReflectPrep preps[TWOCAM_MAX];
    bool prepOn[TWOCAM_MAX] = {false};
    bool overlap[TWOCAM_MAX] = {false};
    for (uint32_t i = 0; cams > i; i++) {
        const TwoCamCamera* c = &t->pair.cam[i];
        if ((hit->mask >> i & 1u) == 0 || !c->on) continue;
        if ((int32_t) c->clip[1] - (int32_t) c->dy >= 0 && (int32_t) c->clip[3] - (int32_t) c->dy <= 240) continue;
        const ComposePiece pc = {
            .panel = c->panel == TWOCAM_PANEL_BOTTOM ? COMPOSE_PANEL_BOTTOM : COMPOSE_PANEL_TOP,
            .op = COMPOSE_OP_TRANSLATE, .alpha = 255u, .dx = (float) c->dx, .dy = (float) c->dy,
            .clipRect = { .x0 = c->clip[0], .y0 = c->clip[1], .x1 = c->clip[2], .y1 = c->clip[3] },
        };
        prepOn[i] = ComposeExtend_reflectPrep(&pc, &view, &preps[i]);
        if (!prepOn[i]) continue;
        for (uint32_t j = 0; cams > j; j++) {
            const TwoCamCamera* o = &t->pair.cam[j];
            if (j == i || (hit->mask >> j & 1u) == 0 || !o->on) continue;
            if (o->panel == c->panel && o->clip[0] < c->clip[2] && c->clip[0] < o->clip[2] &&
                o->clip[1] < c->clip[3] && c->clip[1] < o->clip[3]) {
                overlap[i] = true;
                break;
            }
        }
    }

    CtrStripPart batch[128];
    uint32_t baseN = 0, batchN = 0;
    const bool guarded = !m0bTcReflectFree(hit->keepMode, renderer);
    for (; n > baseN; baseN++) {
        const CtrStripPart* q = &parts[baseN];
        if (!(q->sw > 0.0f && q->sh > 0.0f && q->ys > 0.0f && q->xs != 0.0f) ||
            m0bFastOdd(q->sx) || m0bFastOdd(q->sy) || m0bFastOdd(q->sw) || m0bFastOdd(q->sh) ||
            m0bFastOdd(q->x) || m0bFastOdd(q->y) || m0bFastOdd(q->xs) || m0bFastOdd(q->ys)) {
            t->n.stripReasons[M0B_TC_STRIP_GEOMETRY]++;
            break;
        }
        // An entry with the margin's need: the per-strip hook's renderer bounds and margin row (an estimated rectangle
        // cannot establish that Smart or clipping gives the stock hook an actual bottom edge). Else none (m0bTcReflectFree).
        float top, bottom = 0.0f; // (read only when guarded)
        uint32_t unknown = 0;
        if (guarded && !m0bTcPartYBounds(renderer, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys,
                                         alpha, &unknown, &top, &bottom)) {
            t->n.stripReasons[M0B_TC_STRIP_BOX]++;
            break;
        }
        if (guarded && !(bottom > f->viewY + 2.5f * f->cy)) {
            t->n.stripReasons[M0B_TC_STRIP_EDGE]++;
            break;
        }

        const ComposeExtendPart part = { q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys };
        ComposeExtendPart copies[COMPOSE_EXTEND_REFLECT_MAX], extra[COMPOSE_EXTEND_REFLECT_MAX];
        uint32_t copyN = 0;
        bool conflict = false;
        for (uint32_t i = 0; cams > i; i++) {
            if (!prepOn[i]) continue;
            uint32_t got = ComposeExtend_reflectFast(&part, &preps[i], copyN == 0 ? copies : extra);
            if (got == 0) continue;
            if (copyN != 0 || overlap[i]) {
                t->n.stripReasons[copyN != 0 ? M0B_TC_STRIP_COPIES : M0B_TC_STRIP_OVERLAP]++;
                conflict = true;
                break;
            }
            copyN = got;
        }
        if (conflict) break;
        if (batchN + 1u + copyN > sizeof batch / sizeof batch[0]) {
            t->n.stripReasons[M0B_TC_STRIP_CAPACITY]++;
            break;
        }
        batch[batchN++] = *q;
        for (uint32_t i = 0; copyN > i; i++) {
            const ComposeExtendPart* e = &copies[i];
            batch[batchN++] = (CtrStripPart) { e->sx, e->sy, e->sw, e->sh, e->x, e->y, e->xs, e->ys };
        }
    }
    hit->hitKind = 5;
    return baseN != 0 && m0bTcEmitHookStrips(t, renderer, hit, tpag, batch, batchN, baseN, color, alpha) ? baseN : 0;
}

static M0B_TC_CODE uint32_t m0bTcHookStrips(M0bTc* t, Renderer* renderer, int32_t tpag, const CtrStripPart* parts,
                                          uint32_t n, uint32_t color, float alpha) {
    const Runner* runner = renderer->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    M0bTcFastHit hit;
    uint8_t need = 0, unland = 0;
    uint16_t obj = 0;
    uint32_t oc = 0, key = 0;
    const M0bTcRuleCache* rule = nullptr;
    // LookupCore records misses for stock callers. A rejected speculative lookup
    // is asked again through the camera part entry, which owns the stock counts.
    uint32_t sited = t->n.leanMissSited, miss = t->n.leanMissMiss, unlanded = t->n.leanMissUnland;
    uint32_t row = t->n.declined[M0B_TC_DECLINE_ROW], landed = t->n.declined[M0B_TC_DECLINE_LANDED];
    bool direct = m0bTcLookupCore(t, m0bState, vm, inst, COMPOSE_CALL_SPRITE, tpag, true, &hit, &need, &obj, &oc, &key, &unland, &rule);
    if (!direct && need != 2) {
        unsigned reason = M0B_TC_STRIP_MASK;
        if (need == 1) reason = M0B_TC_STRIP_LATCH;
        else if (need == 3) reason = M0B_TC_STRIP_BOUNDS;
        else if (need == 4 || need == 5) reason = need == 4 ? M0B_TC_STRIP_MARGIN : M0B_TC_STRIP_STAY;
        else if (t->n.leanMissSited != sited) t->n.leanMissSited = sited, reason = M0B_TC_STRIP_UNSITED;
        else if (t->n.leanMissMiss != miss) t->n.leanMissMiss = miss, reason = M0B_TC_STRIP_MISS;
        else if (t->n.leanMissUnland != unlanded) t->n.leanMissUnland = unlanded, reason = M0B_TC_STRIP_UNLANDED;
        else if (t->n.declined[M0B_TC_DECLINE_ROW] != row) t->n.declined[M0B_TC_DECLINE_ROW] = row, reason = M0B_TC_STRIP_ROW;
        else if (t->n.declined[M0B_TC_DECLINE_LANDED] != landed) t->n.declined[M0B_TC_DECLINE_LANDED] = landed, reason = M0B_TC_STRIP_LANDED;
        t->n.stripReasons[reason]++;
        return 0;
    }
    if (hit.mask == 0 || m0bTcExcTracked(m0bState, obj)) {
        t->n.stripReasons[hit.mask == 0 ? M0B_TC_STRIP_MASK : M0B_TC_STRIP_TRACKED]++;
        return 0;
    }
    if (direct) {
        if ((m0bTcDual(t, renderer) & hit.mask) != 0) {
            t->n.stripDual++;
            return 0;
        }
        return m0bTcEmitHookStrips(t, renderer, &hit, tpag, parts, n, n, color, alpha) ? n : 0;
    }
    return m0bTcReflectStrips(t, renderer, &hit, tpag, parts, n, color, alpha);
}
#endif
#endif
// CtrM0b_strips' answer in a camera frame: each strip through the camera entry (one renderer call each), or the route's.
// A build without the draw check, in a frame with no draw hook: the camera entry's lean
// head (m0bTcLean: each strip a numbered, counted draw through the cameras' set of `t->mask`) once for the run, then
// each strip straight to the inner table with the entry's own arguments; the same calls the entry makes, without n
// trips through it (Asriel's rounded edge: 78 strips a frame). With compose_twocam = 1: the inner table's entry's calls
// for the run, its checks taken once (CtrDrawpath_twocamStrips), where it takes the run; its inlined form, where
// M0B_TC_STRIP_ARM says (Old's release as built; else fastrow 65536, with 8192 its check), counted in t->n.l6b.
static M0B_TC_CODE uint32_t m0bTcStrips(Renderer* renderer, int32_t tpag, const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha) {
#ifdef M0B_TC_ID
    if (m0bTc != nullptr) m0bTcIdShut(m0bTc); // (the route below compares the part entry)
#endif
    const Bs* bs = bsState.bs;
    if (bs == nullptr || renderer == nullptr || renderer != bs->renderer || !BS_FRONT_IS(renderer, &bs->outer)) return CTR_STRIPS_ROUTE;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    if (bs->outer.drawSpritePart == nxDrawSpritePart || bs->outer.drawSpritePart == nxDrawSpritePartPlain) {
        // Neon-X records the run whole, or drains (nxTryStrips' nxSync) and the run goes on below through the cameras'
        // own part entry (M0B_TC_CAM_TABLE: no table is written, so a fall during the run leaves the full entries).
        uint32_t nxr = nxTryStrips(renderer, tpag, parts, n, color, alpha);
        if (nxr != 0xFFFFFFFFu) return nxr;
        if (M0B_TC_CAM_TABLE(bs)->drawSpritePart != m0bTcDrawSpritePart) return CTR_STRIPS_ROUTE;
    } else
#endif
    if (bs->outer.drawSpritePart != m0bTcDrawSpritePart) {
        if (renderer->vtable->drawSpritePart == m0bhPart && m0bh.mode == M0BH_RECORD && m0bh.inner.drawSpritePart == m0bTcDrawSpritePart)
            return m0bStripsHoldRecord(renderer->runner->frameCount);
        return CTR_STRIPS_ROUTE;
    }
    if (!CtrRenderer_bsAppBound(renderer)) {
        CtrDrawpath_twocamClose(renderer);
        return CTR_STRIPS_ROUTE;
    }
#ifndef CTRPORT_DRAWCHECK
    M0bTc* t = m0bTc;
    if (__builtin_expect((t->inFull | t->pair.drawHookOn) == 0, 1) && CtrDrawpath_twocamUse(renderer, t->mask)) {
        t->seq += n;
        t->n.draws += n;
        m0bTcCam(t, t->mask, n);
        if (m0bTcOn == 1) {
            if (CtrDrawpath_twocamStrips(renderer, BS_IN->drawSpritePart, tpag, parts, n, color, alpha, M0B_TC_STRIP_ARM(t), t->n.l6b)) {
                t->n.stripRuns[0]++, t->n.stripN[0] += n;
                m0bTcKickEnd(renderer, n, alpha);
                return CTR_STRIPS_TAKEN;
            }
            t->n.stripRuns[1]++, t->n.stripN[1] += n;
        } else {
            t->n.stripRuns[2]++, t->n.stripN[2] += n;
        }
        for (uint32_t j = 0; n > j; j++) {
            const CtrStripPart* q = &parts[j];
            BS_IN->drawSpritePart(renderer, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
        }
        m0bTcKickEnd(renderer, n, alpha);
        return CTR_STRIPS_TAKEN;
    }
#endif
#if defined(CTRPORT_TWOCAM) && !defined(CTRPORT_DRAWCHECK)
    if (t->inFull == 0 && t->pair.drawHookOn != 0 && (M0B_TC_STRIP_ARM(t) & 1u) != 0 && m0bTcOn == 1 && n > 1 && M0B_TC_H2 &&
        m0bFastPlain(renderer->gmlMatrices[MATRIX_WORLD].m)) {
        uint32_t j = 0;
        bool fellBack = false;
        while (n > j) {
            uint32_t taken = m0bTcHookStrips(t, renderer, tpag, parts + j, n - j, color, alpha);
            if (taken != 0) {
                j += taken;
                continue;
            }
            const CtrStripPart* q = &parts[j++];
            if (!fellBack) t->n.stripRuns[3]++, fellBack = true;
            t->n.stripN[3]++;
            M0B_TC_CAM_TABLE(bs)->drawSpritePart(renderer, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
        }
        m0bTcKickEnd(renderer, n, alpha); // (the kick run: every hit's batch and every fallback strip drawn, then the one ask)
        return CTR_STRIPS_TAKEN;
    }
    unsigned reason = M0B_TC_STRIP_WORLD;
    if (t->inFull != 0) reason = M0B_TC_STRIP_FULL;
    else if (t->pair.drawHookOn == 0) reason = M0B_TC_STRIP_NO_HOOK;
    else if ((M0B_TC_STRIP_ARM(t) & 1u) == 0) reason = M0B_TC_STRIP_L6B_OFF;
    else if (m0bTcOn != 1) reason = M0B_TC_STRIP_MODE;
    else if (n <= 1) reason = M0B_TC_STRIP_ONE;
    else if (!M0B_TC_H2) reason = M0B_TC_STRIP_H2_OFF;
    t->n.stripReasons[reason]++;
#endif
    m0bTc->n.stripRuns[3]++, m0bTc->n.stripN[3] += n;
    for (uint32_t j = 0; n > j; j++) {
        const CtrStripPart* q = &parts[j];
        M0B_TC_CAM_TABLE(bs)->drawSpritePart(renderer, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
    }
    m0bTcKickEnd(renderer, n, alpha);
    return CTR_STRIPS_TAKEN;
}
#ifndef CTRPORT_DRAWCHECK
#undef M0B_TC_STRIP_ARM
#undef M0B_TC_G255_RELEASE_FASTROW
#endif
#endif

// ---[ The counts by epoch (M0bTcEpochs, beside M0bTc) ]---
// The pacer's edge due this frame (z_pacealign.c, UNDERTALE only: a bench window's first frame, or the one after its
// last, set by the bench's step before this frame's Step and cut at this frame's end). Weak: absent in DELTARUNE.
bool CtrBench_paceCutDue(void) __attribute__((weak));
static const char m0bTcEpochWhy[M0B_TC_EP_WHYS][8] M0B_TC_RO = { "first", "room", "stage", "back", "edge", "report", "bench" };
// The open epoch, closed for `why`: its counts since it began, into `done` (or added to the last when it is full).
static M0B_TC_CODE void m0bTcEpochClose(M0bTc* t, uint8_t why) {
    M0bTcEpochs* s = &t->ep;
    M0bTcEpoch* e = &s->open;
    if (e->attempts == 0) return;
    for (uint32_t i = 0; 4u > i; i++) e->refused[i] = t->n.falls[i + 1] - s->base[i];
    e->requests = t->n.draws - s->base[4];
    e->unfinished += e->pending;
    e->pending = 0;
    e->closed = why;
    s->next = why;
    if (s->count < M0B_TC_EPOCHS) {
        s->done[s->count++] = *e;
    } else {
        M0bTcEpoch* d = &s->done[M0B_TC_EPOCHS - 1];
        if (e->first > d->last + 1) d->skipped += (uint32_t) (e->first - d->last - 1);
        d->last = e->last, d->closed = e->closed, d->merged += 1u + e->merged;
        d->attempts += e->attempts, d->skipped += e->skipped, d->repeated += e->repeated;
        d->requested += e->requested, d->idle += e->idle, d->fell += e->fell, d->unfinished += e->unfinished;
        for (uint32_t i = 0; 4u > i; i++) d->refused[i] += e->refused[i];
        d->requests += e->requests;
    }
    memset(e, 0, sizeof *e);
}
// m0bTcFrame's attempt (the cameras' state there): the open epoch closed at a boundary, then this attempt in it.
static M0B_TC_CODE void m0bTcEpochAsk(M0bTc* t, int32_t room, int32_t group, uint32_t stage) {
    M0bTcEpochs* s = &t->ep;
    M0bTcEpoch* e = &s->open;
    int32_t f = m0bGameFrame();
    bool due = &CtrBench_paceCutDue != nullptr && CtrBench_paceCutDue();
    if (e->attempts != 0) {
        uint8_t why = e->room != (int16_t) room || e->group != (int16_t) group ? M0B_TC_EP_ROOM
                      : e->stage != stage                                     ? M0B_TC_EP_STAGE
                      : f < e->last                                           ? M0B_TC_EP_BACK
                      : f != e->last && due                                   ? M0B_TC_EP_EDGE
                                                                              : M0B_TC_EP_FIRST;
        if (why != M0B_TC_EP_FIRST) m0bTcEpochClose(t, why);
    }
    s->frameDraws = t->n.draws;
    if (e->attempts++ == 0) {
        e->seq = ++s->seq;
        e->first = e->last = f;
        e->room = (int16_t) room, e->group = (int16_t) group, e->stage = stage;
        e->opened = due ? M0B_TC_EP_EDGE : s->next;
        for (uint32_t i = 0; 4u > i; i++) s->base[i] = t->n.falls[i + 1];
        s->base[4] = t->n.draws;
        return;
    }
    if (f == e->last) e->repeated++;
    else e->skipped += (uint32_t) (f - e->last - 1);
    e->last = f;
}
// m0bTcDone's: the admitted frame's class (its attempt's, when the open epoch holds it).
static M0B_TC_CODE void m0bTcEpochEnd(M0bTc* t) {
    M0bTcEpoch* e = &t->ep.open;
    if (e->pending == 0) return;
    e->pending = 0;
    if (t->fell != 0) e->fell++;
    else if (t->n.draws != t->ep.frameDraws) e->requested++;
    else e->idle++;
}
// m0bTcReport's, after its lines and before its counts go: the open epoch closed by the report (or the bench's end), then
// each closed epoch's line in order and the report's summary of them (tools/analysis/twocam_epochs.py reads them). A
// report with no attempt since the one before says nothing.
static M0B_TC_CODE void m0bTcEpochSay(M0bTc* t) {
    M0bTcEpochs* s = &t->ep;
    m0bTcEpochClose(t, s->cause != 0 ? s->cause : M0B_TC_EP_REPORT);
    s->cause = 0;
    if (s->count == 0) return;
    s->report++;
    uint32_t attempts = 0;
    for (uint32_t i = 0; s->count > i; i++) {
        const M0bTcEpoch* e = &s->done[i];
        attempts += e->attempts;
        logInfo("m0btc-epoch: report %u epoch %u: room %d group %d stage %u, post-Step frames %d-%d: %u attempts, %u frames skipped, "
                "%u repeated; admitted frames: %u with camera-entry requests, %u without, %u fell back, %u unfinished; refused at "
                "the start: %u no camera place, %u frame hook, %u no camera, %u observers; %u camera-entry requests; opened by %s, "
                "closed by %s; %u merged\n",
                (unsigned) s->report, (unsigned) e->seq, (int) e->room, (int) e->group, (unsigned) e->stage, (int) e->first, (int) e->last,
                (unsigned) e->attempts, (unsigned) e->skipped, (unsigned) e->repeated, (unsigned) e->requested, (unsigned) e->idle,
                (unsigned) e->fell, (unsigned) e->unfinished, (unsigned) e->refused[0], (unsigned) e->refused[1], (unsigned) e->refused[2],
                (unsigned) e->refused[3], (unsigned) e->requests, m0bTcEpochWhy[e->opened], m0bTcEpochWhy[e->closed], (unsigned) e->merged);
    }
    logInfo("m0btc-epochs: report %u: %u epochs, %u to %u, %u attempts\n", (unsigned) s->report, (unsigned) s->count,
            (unsigned) s->done[0].seq, (unsigned) s->done[s->count - 1u].seq, (unsigned) attempts);
    s->count = 0;
}
// ---[ The frame ]---
// m0bViews' camera frame, after the full entries are in `o`: true when this frame is the cameras' (the entries
// replaced), false when it stays the composer's (counted, a line for the first few).
static M0B_TC_CODE bool m0bTcFrame(M0b* m, Bs* bs, RendererVtable* o) {
    if (m0bTc == nullptr) m0bTc = (M0bTc*) calloc(1, sizeof(M0bTc));
    M0bTc* t = m0bTc;
    if (t == nullptr) return m0bTcSay(nullptr, M0B_TC_FALL_NO_STATE, m0bTcNoStateFrame(m)), m0bTcHgGo.refused(m->battle.group, o), false; // the entries as they are
#ifdef M0B_TC_ID
    m0bTcIdShut(t); // (before any of the frame's writes; m0bTcDone shut it already)
#endif
#ifndef CTRPORT_M0B_T1
    // The lab and -pt forms' handoff: a battle that reaches the cameras with another room,
    // group or generation than their counts' (m0bViews' admission of a new battle state with no leave between: another
    // group in the room, or the same room and group made again) first has the counts so far said and zeroed with the
    // room and group they were counted in, as the leave's report does, and the open epoch closed there: as a room
    // boundary for another room or group (m0bTcEpochAsk's own close), by the report for a new generation. The state's
    // first attempt has no counts. The report's flush of the cameras' seen counts is left to the frame's end (m0bTcDone),
    // so the cameras take nothing from this.
    if (t->room != (int16_t) m->battle.room || t->group != (int16_t) m->battle.group || t->battleGen != m->battle.gen) {
        if (t->ep.seq != 0) {
            uint8_t seen = t->seenDirty;
            t->seenDirty = 0;
            t->ep.cause = t->room != (int16_t) m->battle.room || t->group != (int16_t) m->battle.group ? M0B_TC_EP_ROOM : 0;
            m0bTcReport();
            t->seenDirty = seen;
        }
        t->battleGen = m->battle.gen;
    }
#endif
    m0bTcEpochAsk(t, m->battle.room, m->battle.group, m->stage); // this attempt, in its epoch
    if (t->room != (int16_t) m->battle.room || t->group != (int16_t) m->battle.group) {
        t->room = (int16_t) m->battle.room;
        t->group = (int16_t) m->battle.group;
        memset(t->said, 0, sizeof t->said);
        memset(t->saidPre, 0, sizeof t->saidPre);
        memset(t->preKeys, 0, sizeof t->preKeys);
        t->preFull = 0;
    }
    t->live = 0;
    t->fell = 0;
    t->inFull = 0;
    // (m->today stays m0bViews' legacy Split's table through every refusal below; it is kept and replaced at the end)
    // A scene with declared observers: their reads are answered from what the frame's draws committed (Compose_commit's
    // commitObserved), and a camera frame commits none. Its frames stay the composer's (twocamspec-2's question 1), unless
    // Neon-X records the frame and every observer is a Top-only Step-time reader (nxTakesObservers, H3).
    if (m->frame.observerCount != 0
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        && !nxTakesObservers(m, bs)
#endif
    ) {
        t->n.falls[M0B_TC_FALL_OBSERVERS]++;
        m0bTcSay(t, M0B_TC_FALL_OBSERVERS, m->frame.observerCount);
        return m0bTcHgGo.refused(m->battle.group, o), false;
    }
    ComposeCameraPlace place;
    if (!Compose_cameraPlace(&m->frame, &place)) {
        t->n.falls[1]++;
        m0bTcSay(t, 1, 0);
        return m0bTcHgGo.refused(m->battle.group, o), false;
    }
    uint8_t why;
#ifdef M0B_TC_ID
    nxIdAsk(m, bs); // (the next frame hook's identity ask, before any camera is seated)
#endif
    if (!TwoCam_beginFrame(&place, &m->frame, &t->pair, &why)) {
        t->n.refusedFrames[why < TWOCAM_REFUSE_CLASSES ? why : TWOCAM_REFUSE_OTHER]++;
        t->n.falls[2]++;
        m0bTcSay(t, 2, why);
        return m0bTcHgGo.refused(m->battle.group, o), false;
    }
    t->mask = TwoCam_onMask(&t->pair);
#ifdef CTR_TC_MEASURE
    if (m0bTcSample != 0) m0bTcKickFrame(t, bs->renderer);
#endif
    if (t->mask == 0) {
        t->n.falls[3]++;
        m0bTcSay(t, 3, 0);
        return m0bTcHgGo.refused(m->battle.group, o), false;
    }
    t->full = *o;
    t->seq = 0;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    if (nxShouldBumpCacheGen(m, t))
#endif
    t->cacheGen++;
    if (__builtin_expect(t->cacheGen == 0, 0)) {
        memset(t->objCache, 0, sizeof(t->objCache));
        memset(t->keyCache, 0, sizeof(t->keyCache));
        memset(t->ruleCache, 0, sizeof(t->ruleCache));
        memset(t->latchCache, 0, sizeof(t->latchCache));
        t->lastCustom.gen = 0;
        t->cacheGen = 1;
    }
    t->n.frames++;
    t->dual = -1; // (the frame's dual cameras: asked once its puts are built, m0bTcDual)
    CtrDrawpath_twocamBegin(bs->renderer, &t->pair);
    o->drawSprite = M0B_TC_SPRITE_ENTRY;
    o->drawSpritePart = m0bTcDrawSpritePart;
    o->drawSpritePartColor = m0bTcDrawSpritePartColor;
    o->drawSpritePos = m0bTcDrawSpritePos;
    o->drawRectangle = m0bTcDrawRectangle;
    o->drawRectangleColor = m0bTcDrawRectangleColor;
    o->drawLine = m0bTcDrawLine;
    o->drawLineColor = m0bTcDrawLineColor;
    o->drawTriangle = m0bTcDrawTriangle;
    if (o->drawTriangleFan != nullptr) o->drawTriangleFan = m0bTcDrawTriangleFan;
    if (o->drawLines != nullptr) o->drawLines = m0bTcDrawLines;
    o->drawText = m0bTcDrawText;
    o->drawTextColor = m0bTcDrawTextColor;
    o->drawTextUI = m0bTcDrawTextUI;
    o->primitiveEnd = m0bTcPrimitiveEnd;
    o->drawVertexBuffer = m0bTcDrawVertexBuffer;
    o->clearScreen = m0bTcClearScreen;
    if (o->drawTile != nullptr) o->drawTile = m0bTcDrawTile;
    if (o->drawSpriteTiled != nullptr) o->drawSpriteTiled = m0bTcDrawSpriteTiled;
    o->drawSurface = m0bTcDrawSurface;
    o->drawSurfaceColor = m0bTcDrawSurfaceColor;
    if (o->drawSurfaceTiled != nullptr) o->drawSurfaceTiled = m0bTcDrawSurfaceTiled;
    if (o->drawTiledPart != nullptr) o->drawTiledPart = m0bTcDrawTiledPart;
    // The kept last draw's slot open (m0bViews' m0bRetainOn rule; m0bMode is M0B_PLACED here): its two entries.
    m0bRetainOn = m->retainRow != COMPOSE_PACK_NONE && m0bRuleRetainPhase(&m->retain) != M0B_RETAIN_RETIRED;
    if (__builtin_expect(m0bRetainOn != 0, 0)) {
        t->n.retainFrames++;
        o->drawSprite = m0bTcRetainSprite;
        o->drawRectangle = m0bTcRetainRect;
    }
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    nxBeginFrame(t, m, bs, o);
#endif
    t->live = 1, t->ep.open.pending = 1, t->legacy = m->today; // only a taken frame owns the table and awaits its end
    m->today = *o, m->today.createSpriteFromSurface = t->legacy.createSpriteFromSurface; // M0B_T (no m0bCapture loop)
    return m0bTcHgGo.arm(t, m, o, bs->renderer->runner), true; // (Hyper Goner's hooks last, in front of the camera entries)
}

// CtrM0b_done's, before the hold reads the frame (m0bhDone): the frame's draw count in m->sequence (every draw and
// clear the entries numbered, as the full entries count them), and the draw path's counts.
static M0B_TC_CODE void m0bTcDone(M0b* m) {
    M0bTc* t = m0bTc;
    if (t == nullptr || (!t->live && !t->fell)) return;
#ifdef M0B_TC_ID
    m0bTcIdShut(t); // (its run counted, the camera part entry back)
#endif
    if (t->live) m->sequence = t->seq;
    else if (m->sequence > t->seq) t->n.fellDraws += m->sequence - t->seq;
    if (t->live) m->today = t->legacy; // (M0B_T legacy Split's again)
    uint32_t dp[2];
    CtrDrawpath_twocamTake(dp);
    t->n.opens += dp[0];
    m0bTcCamFlush(t);
    m0bTcSeenFlush(t);
    t->camMask = 0;
    m0bTcEpochEnd(t); // (the frame's class in its epoch)
    t->live = 0;
    t->fell = 0;
}

// The battle's counts, at its end (CtrM0b_leave).
static M0B_TC_CODE void m0bTcReport(void) {
    M0bTc* t = m0bTc;
    if (t == nullptr) return;
#ifdef M0B_TC_ID
    m0bTcIdShut(t);
#endif
    m0bTcCamFlush(t);
    m0bTcSeenFlush(t);
    const M0bTcCount* c = &t->n;
    if (c->frames != 0 || c->falls[1] + c->falls[2] + c->falls[3] + c->falls[4] != 0) {
        char slots[11 * TWOCAM_MAX + 1];
        uint32_t k = 0;
        for (uint32_t i = 0; TWOCAM_MAX > i; i++)
            k += (uint32_t) snprintf(slots + k, sizeof slots - k, m0bTcSlotFmt + (i == 0), (unsigned) c->slots[i]);
        logInfo("m0btc: room %d group %d: %u camera frames, %u draws (%u to surfaces), %u clears, %u sets opened; camera draws by slot: %s; "
                "%u mask switches; draw hook: %u answered, %u as the "
                "cameras, %u as pieces (%u pieces refused), %u by the composer's pieces, %u nowhere; %u the existing way by the cameras; frames "
                "back on the per-draw route: %u (set refused), %u (no camera place), %u (hook refused: group fade %u, repeat %u, two endpoint %u, "
                "other %u), %u (no camera), %u draws after a fall; frames of a scene with declared observers: %u; strip runs (strips): L6 took "
                "%u (%u), L6 refused %u (%u), L3s's loop %u (%u), through the camera part entry %u (%u)\n",
                (int) t->room, (int) t->group, (unsigned) c->frames, (unsigned) c->draws, (unsigned) c->surfaces, (unsigned) c->clears,
                (unsigned) c->opens, slots, (unsigned) c->switches, (unsigned) c->answered, (unsigned) c->plain, (unsigned) c->pieced,
                (unsigned) c->refusedPieces, (unsigned) c->routed, (unsigned) c->none, (unsigned) c->today, (unsigned) c->falls[0],
                (unsigned) c->falls[1], (unsigned) c->falls[2], (unsigned) c->refusedFrames[TWOCAM_REFUSE_GROUP_FADE],
                (unsigned) c->refusedFrames[TWOCAM_REFUSE_REPEAT], (unsigned) c->refusedFrames[TWOCAM_REFUSE_TWO_ENDPOINT],
                (unsigned) c->refusedFrames[TWOCAM_REFUSE_OTHER], (unsigned) c->falls[3], (unsigned) c->fellDraws, (unsigned) c->falls[4],
                (unsigned) c->stripRuns[0], (unsigned) c->stripN[0], (unsigned) c->stripRuns[1], (unsigned) c->stripN[1],
                (unsigned) c->stripRuns[2], (unsigned) c->stripN[2], (unsigned) c->stripRuns[3], (unsigned) c->stripN[3]);
        if (c->stripDual != 0)
            logInfo("m0btc: room %d group %d: hook strip attempts declined for dual-camera ink %u\n",
                    (int) t->room, (int) t->group, (unsigned) c->stripDual);
        static const char stripReason[M0B_TC_STRIP_REASONS][30] M0B_TC_RO = {
            "full entry", "no hook", "L6b off", "mode not L6", "fewer than two strips", "H2 off", "world transform",
            "unsited lookup", "cache miss", "unlanded", "row with no mask", "landed with no plain mask", "latch guard",
            "rule bounds guard", "margin guard", "no mask", "tracked object", "camera set refused", "REFLECT geometry",
            "REFLECT box unproved", "REFLECT bottom guard", "REFLECT overlapping cameras", "REFLECT copies on two cameras",
            "REFLECT batch capacity", "stay guard",
        };
        for (unsigned i = 0; i < M0B_TC_STRIP_REASONS; i++)
            if (c->stripReasons[i] != 0)
                logInfo("m0btc: room %d group %d: hook strips %s %u\n",
                        (int) t->room, (int) t->group, stripReason[i], (unsigned) c->stripReasons[i]);
        const uint32_t* b = c->l6b;
        if (b[0] != 0)
            logInfo("m0btc: room %d group %d: L6b took %u runs; strips across tiles %u, to partEmit %u, to their own call %u, culled whole %u, "
                    "from a seam copy %u; check: %u compared, %u differ, %u not comparable; fractional-alpha runs %u\n",
                    (int) t->room, (int) t->group, (unsigned) b[0], (unsigned) b[1], (unsigned) b[2], (unsigned) b[3], (unsigned) b[4],
                    (unsigned) b[5], (unsigned) b[6], (unsigned) b[7], (unsigned) b[8], (unsigned) b[16]);
        if (b[6] != 0 || b[8] != 0)
            logInfo("m0btc: room %d group %d: L6b incomparable: ring wrap or flush %u, quad limit %u, unaligned batch start %u, "
                    "texture absent from batch %u\n",
                    (int) t->room, (int) t->group, (unsigned) b[17], (unsigned) b[18], (unsigned) b[19], (unsigned) b[20]);
        if (c->stripRuns[1] != 0)
            logInfo("m0btc: room %d group %d: L6 refused: unsupported entry %u, zero alpha byte %u, bone piece list unready %u, "
                    "bone piece object %u\n",
                    (int) t->room, (int) t->group, (unsigned) b[21], (unsigned) b[22], (unsigned) b[23], (unsigned) b[24]);
        if ((b[9] | b[10] | b[11] | b[12] | b[13] | b[14] | b[15]) != 0)
            logInfo("m0btc: room %d group %d: L6b refused runs: alpha under 1 %u, a palette's next texture %u, the renderer's state %u, "
                    "Smart's item unknown %u, Smart's item fine %u, page unknown %u, a kept pattern %u\n",
                    (int) t->room, (int) t->group, (unsigned) b[9], (unsigned) b[10], (unsigned) b[11], (unsigned) b[12], (unsigned) b[13],
                    (unsigned) b[14], (unsigned) b[15]);
        // Always said, zeros too: the zero-late gate (tools/analysis/twocam_prepass_gate.py) fails a camera room with
        // no total, so a log cut short never reads as zero.
        logInfo("m0btc: room %d group %d: pre-pass UNEXPECTED: %u draws with top clips cut to the target's columns, %u draws sent "
                "their frame to its full entries, %u pieces refused after the pre-pass (M0B_TWOCAM_PREPASS_TOTAL)\n",
                (int) t->room, (int) t->group, (unsigned) c->sideCut, (unsigned) c->preFell, (unsigned) c->lateRefused);
        if (c->lingers != 0)
            logInfo("m0btc: room %d group %d: %u lingering copies asked in camera frames, each the adapter's own draw\n", (int) t->room,
                    (int) t->group, (unsigned) c->lingers);
        if (c->retainFrames != 0)
            logInfo("m0btc: room %d group %d: %u camera frames with the kept last draw's slot open: %u sprite draws of its row's objects and "
                    "%u rectangles of its fill's objects through the composer's per-draw entries (the keep and the replay)\n",
                    (int) t->room, (int) t->group, (unsigned) c->retainFrames, (unsigned) c->retainSprites, (unsigned) c->retainFills);
        if (M0B_TC_H2)
            logInfo("m0btc-h4: H2=%u H3=%u: leanHits=%u (obj=%u key=%u row=%u cb=%u ref=%u unl=%u) leanMiss(sited=%u unland=%u miss=%u) "
                    "batchHits=%u batchScan=%u batchRule=%u batchUnl=%u batchCustom=%u runCustom=%u h3Refused=%u boxUnknown=%u quickRows=%u "
                    "declined(row=%u landed=%u latch=%u bounds=%u margin=%u reflect=%u stay=%u)\n",
                    (unsigned) M0B_TC_H2, (unsigned) M0B_TC_H3, (unsigned) c->leanHits, (unsigned) c->leanObjHits, (unsigned) c->leanKeyHits,
                    (unsigned) c->leanRowHits, (unsigned) c->leanCbHits, (unsigned) c->leanRefHits, (unsigned) c->leanUnlandHits,
                    (unsigned) c->leanMissSited, (unsigned) c->leanMissUnland, (unsigned) c->leanMissMiss,
                    (unsigned) c->batchHits, (unsigned) c->batchScanHits, (unsigned) c->batchRuleHits, (unsigned) c->batchUnlandHits,
                    (unsigned) c->batchCustom, (unsigned) c->runCustom, (unsigned) c->h3Refused, (unsigned) c->boxUnknown, (unsigned) c->quickRows,
                    (unsigned) c->declined[M0B_TC_DECLINE_ROW], (unsigned) c->declined[M0B_TC_DECLINE_LANDED],
                    (unsigned) c->declined[M0B_TC_DECLINE_LATCH], (unsigned) c->declined[M0B_TC_DECLINE_BOUNDS],
                    (unsigned) c->declined[M0B_TC_DECLINE_MARGIN], (unsigned) c->declined[M0B_TC_DECLINE_REFLECT],
                    (unsigned) c->declined[M0B_TC_DECLINE_STAY]);
        m0bTcExcSay(t, c); // H19 EXC_LEAN's m0btc-exc line (defined before m0bTcSay; its T1 code is ctr_m0b_twocam.inc:3375)
        if (c->inkDraws != 0)
            logInfo("m0btc: room %d group %d: %u draws (a run's groups once) put by their ink under a dual camera, %u boxes asked for it\n",
                    (int) t->room, (int) t->group, (unsigned) c->inkDraws, (unsigned) c->inkBoxes);
        uint32_t asks = 0;
        for (uint32_t i = 0; CTR_TCQ_WHYS > i; i++) asks += c->quick[i];
        if (asks != 0)
            logInfo("m0btc-quick: room %d group %d: %u quick asks: %u taken; to DrawPC: state %u, projection %u, pixgrid %u, scale %u, "
                    "smart %u, cold %u, sym %u, range %u, not a placed sprite %u, edge %u\n",
                    (int) t->room, (int) t->group, (unsigned) asks, (unsigned) c->quick[CTR_TCQ_TAKEN], (unsigned) c->quick[CTR_TCQ_STATE],
                    (unsigned) c->quick[CTR_TCQ_PROJECTION], (unsigned) c->quick[CTR_TCQ_PIXGRID], (unsigned) c->quick[CTR_TCQ_SCALE],
                    (unsigned) c->quick[CTR_TCQ_SMART], (unsigned) c->quick[CTR_TCQ_COLD], (unsigned) c->quick[CTR_TCQ_SYM],
                    (unsigned) c->quick[CTR_TCQ_RANGE_OUT], (unsigned) c->quick[CTR_TCQ_NOTSPRITE], (unsigned) c->quick[CTR_TCQ_EDGE]);
        // Hunt #9's levers since the last line (twocam.h TWOCAM_LAB_COUNT_*): a row's arm is read from these.
        if (TwoCam_labOn != 0u)
            logInfo("m0btc-h9: gate40=%u%s asgkeep=%u%s: frames the gate opened under %u calls %u; sets replaced %u, runs kept "
                    "open %u, empty batches held again %u\n",
                    (unsigned) ((TwoCam_labOn & TWOCAM_LAB_H9_GATE40) != 0u), m0bTcH9Note(TWOCAM_LAB_H9_GATE40),
                    (unsigned) ((TwoCam_labOn & TWOCAM_LAB_H9_ASGKEEP) != 0u), m0bTcH9Note(TWOCAM_LAB_H9_ASGKEEP),
                    80u, (unsigned) TwoCam_labCount[TWOCAM_LAB_COUNT_GATE40], (unsigned) TwoCam_labCount[TWOCAM_LAB_COUNT_KEEP_ASK],
                    (unsigned) TwoCam_labCount[TWOCAM_LAB_COUNT_KEPT], (unsigned) TwoCam_labCount[TWOCAM_LAB_COUNT_REHELD]);
        // The upright fine draw since the last line (twocam.h TWOCAM_H10_*): its engagement in a row's or a
        // picture's arm, and its key table's use (hits are asks less fills).
        if (TwoCam_h10Built != 0u)
            logInfo("m0btc-h10: room %d group %d: upright=%u: asked %u: drawn %u, the full way %u, the old path %u; key table "
                    "asks %u, fills %u\n",
                    (int) t->room, (int) t->group, (unsigned) (TwoCam_h10Off == 0u),
                    (unsigned) (TwoCam_h10Count[TWOCAM_H10_OLD] + TwoCam_h10Count[TWOCAM_H10_FULL] + TwoCam_h10Count[TWOCAM_H10_DRAWN]),
                    (unsigned) TwoCam_h10Count[TWOCAM_H10_DRAWN], (unsigned) TwoCam_h10Count[TWOCAM_H10_FULL],
                    (unsigned) TwoCam_h10Count[TWOCAM_H10_OLD], (unsigned) TwoCam_h10Count[TWOCAM_H10_KEY_ASKS],
                    (unsigned) TwoCam_h10Count[TWOCAM_H10_KEY_FILLS]);
#ifndef CTRPORT_M0B_T1
        m0bTcCapSay(t); // (the lab and -pt forms: the cap these frames had)
#endif
    }
#ifdef CTR_TC_MEASURE
    if (m0bTcSetFrames != 0)
        logInfo("m0btc-kick: room %d group %d: K=%u; camera sets hash %08x over %u camera frames\n", (int) t->room, (int) t->group,
                (unsigned) m0bTcKick, (unsigned) m0bTcSetHash, (unsigned) m0bTcSetFrames);
    m0bTcSetFrames = 0;
#endif
#if defined(CTRPORT_STRIPFRONT)
    CtrGpu_twocamKickReport();
#endif
    m0bTcEpochSay(t), M0B_TC_COUNTS_CLEAR(&t->n, 0, sizeof(t->n)); // (the counts by epoch, after the report's lines)
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    nxReport(t->room, t->group);
#endif
    memset(TwoCam_labCount, 0, sizeof(TwoCam_labCount));
    memset(TwoCam_h10Count, 0, sizeof(TwoCam_h10Count));
    t->live = 0;
}

// The bench's end (ctr_benchmark.c finish(), BENCH_BEGIN_CONSOLE): inside a battle, the counts so far, as at its end,
// the frame's state the game's to go on with; then the console opened as finish opens it in other builds (one call
// here, so finish's code is the camera-off build's).
#ifdef CTRPORT_G95BURST
// g95burst (engine/src/z_g95burst.inc) stays off while the M0B trace runs.
bool G95Burst_tracing(void);
M0B_TC_CODE bool G95Burst_tracing(void) { return m0bTrace != 0; }
#endif
M0B_TC_CODE void CtrM0b_twocamBenchEnd(void) {
    M0bTc* t = m0bTc;
    if (t != nullptr) {
        uint8_t live = t->live; t->ep.cause = M0B_TC_EP_BENCH; // (the epoch the report closes ends at the bench's end)
        m0bTcReport();
        t->live = live;
    }
#if defined(CTRPORT_G95BURST) && defined(G95BURST_COUNT)
    void G95Burst_report(void);
    G95Burst_report();
#endif
    CtrLog_beginConsole();
}

// Hyper Goner's hooks in a camera frame (ctr_m0b_hgargs.inc). m0bTcFrame's
// last step, after t->full and m->today are taken: the composer's m0bHgFrame (the bind, the live box and body, the
// line once Hyper Goner is over) puts its hooks in front of the camera entries, then m0bHgOver puts the cover under
// the box's hook and in front of the sprite entry, and the floor-gated ray hook (m0bHgFloorLine) in place of the
// ray's. That hook draws the game's ray through the cameras and its added segment through m0bTcHgSeg.
// The cover's sprite hook (m0bHgSprite) stands in front of the camera sprite entry (or the full one after a fall).
// The draw it leaves out reaches neither, adds no call and binds no target.
// (This code names no hook: each is read from the table.)
static M0B_TC_CODE void m0bTcHgArm(M0bTc* t, M0b* m, RendererVtable* o, const Runner* runner) {
    M0bHgRectFn rect = o->drawRectangle;
    M0bHgLineFn cam = o->drawLineColor;
    M0bHgSpriteFn sprite = o->drawSprite;
    m0bTcHgFrameAt(m, o, runner);
    m0bHgOver(o, rect, cam, runner);
    t->hgRect = o->drawRectangle != rect ? o->drawRectangle : nullptr; // (m0bHgRect, the cover's m0bHgCoverRect under it)
    t->hgSprite = o->drawSprite != sprite ? o->drawSprite : nullptr;   // (m0bHgSprite)
    t->hgLine = nullptr;
    if (o->drawLineColor == cam) return;
    t->hgLine = o->drawLineColor, t->hgCam = cam; // (m0bHgFloorLine, in front of the camera entry)
    m0bHg.line = m0bTcHgSeg, o->drawLineColor = m0bTcHgRay;
}
// A line call in a live camera frame: the ray hook's, its draws counted from the first (m0bTcHgSeg).
static M0B_TC_CODE void m0bTcHgRay(Renderer* r, float x1, float y1, float x2, float y2, float width, uint32_t c1, uint32_t c2, float alpha) {
    M0bTc* t = m0bTc;
    t->hgPhase = 0;
    t->hgLine(r, x1, y1, x2, y2, width, c1, c2, alpha);
}
// The ray hook's first call is the game's line, through the camera entry it stood in front of. Its added segment
// is counted here, then recorded by Neon-X or placed by the frame's full entry: the one-panel place puts it on
// Bottom, which has no camera then. A surface's draw goes as the game asked. A fall in the game's line hands
// the hook the full entry for the segment (m0bTcHgFell).
static M0B_TC_CODE void m0bTcHgSeg(Renderer* r, float x1, float y1, float x2, float y2, float width, uint32_t c1, uint32_t c2, float alpha) {
    M0bTc* t = m0bTc;
    if (t->hgPhase++ == 0) {
        t->hgCam(r, x1, y1, x2, y2, width, c1, c2, alpha);
    } else if (!m0bTcCounted(t, r)) {
        BS_IN->drawLineColor(r, x1, y1, x2, y2, width, c1, c2, alpha);
    } else if (M0B_TC_NX_HG_SEG(r, x1, y1, x2, y2, width, c1, c2, alpha)) {
        return;
    } else { M0B_TC_NX_DIRECT(r, false); // (Neon-X's recorded draws first: they were called first)
        CtrDrawpath_twocamClose(r);
        m0bTcFullBegin(t, nullptr);
        t->full.drawLineColor(r, x1, y1, x2, y2, width, c1, c2, alpha);
        m0bTcFullEnd(t); M0B_TC_NX_DIRECT(r, true);
    }
}
// A live camera frame handed to its full entries (m0bTcFall), with `hr`, `hl` and `hs` its rectangle, line and sprite
// entries before the copy: a hook this frame's m0bTcHgArm put (and still in place) stands in front of the full entry
// now, as in the composer's frame, once: m0bHgRect over the cover's m0bHgCoverRect over the full entry (m0bHgc.rect),
// the ray hook over the full entry (m0bHg.line), m0bHgSprite over the full entry (m0bHgc.sprite). Later calls are
// hooked once through the full entries; a ray in flight adds its segment through the full entry.
static M0B_TC_CODE void m0bTcHgFell(M0bTc* t, RendererVtable* o, M0bHgRectFn hr, M0bHgLineFn hl, M0bHgSpriteFn hs) {
    if (t->hgRect != nullptr && hr == t->hgRect) m0bHgc.rect = o->drawRectangle, o->drawRectangle = hr;
    if (t->hgLine != nullptr && hl == m0bTcHgRay) m0bHg.line = o->drawLineColor, o->drawLineColor = t->hgLine;
    if (t->hgSprite != nullptr && hs == t->hgSprite) m0bHgc.sprite = o->drawSprite, o->drawSprite = hs;
}
// A frame m0bTcFrame refused at its start, in Asriel's G255 (group 255) with the rays' object bound: the floor's line
// entry and the cover's clear entry (ctr_m0b_hgargs.inc's m0bHgPreseat), before m0bViews' fast entries and m0bHeatFrame.
// Each frame's entries are m0bViews' anew, so nothing is left for the next frame or room.
static M0B_TC_CODE void m0bTcHgRefused(int32_t group, RendererVtable* o) {
    if (group == 255 && 0 <= m0bHg.body) m0bHgPreseat(o);
}
static const volatile M0bTcHgGo m0bTcHgGo M0B_TC_HG_GO = { m0bTcHgArm, m0bTcHgFell, m0bTcHgRefused };
#if defined(CTRPORT_STRIPFRONT)
// The strips front's entry in a two-camera build (ctr_stripfront.h's CTR_STRIPS_FN, weak in z_stripfront.c's sfFlush):
// a live camera frame is the cameras' (m0bTcStrips), every other call the adapter's body
// (ctr_m0b_fast.inc's CtrM0b_strips), each given the call's operands as they came and its answer returned as it is. The
// dispatch sits here rather than at the head of the body so that the body keeps its stock name, bytes and slot in
// .text_m0b_lean; last in this file, so that no other function of the cameras' area moves for it.
M0B_TC_CODE uint32_t CtrM0b_twocamStrips(Renderer* renderer, int32_t tpag, const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha) {
    if (__builtin_expect(m0bTcOn != 0, 0) && m0bTcIsLive()) return m0bTcStrips(renderer, tpag, parts, n, color, alpha);
    return CtrM0b_strips(renderer, tpag, parts, n, color, alpha);
}
#endif

// ---[ TC_EXC_OPT (h18check KEEP), appended: .text_tcexcship ]---------------------------------------------------------
// Each function here is reached by one existing call made through it with the same arguments and answer (the existing
// caller keeps its size and place; only its call's target is this function), and it makes that call itself. Nothing
// here is a switch: M0B_TC_EXCOPT_BOX and M0B_TC_EXCOPT_TOP are constant 1 in a camera product.
#if M0B_TC_EXCOPT_BOX
// m0bTcOperands' bounds (m0bTcBounds): their ACTUAL box, not a text's, is the ink m0bTcInkOf gives the draw when it asks
// (its m0bTcBounds of the same draw, in this ask: nothing it reads changes before the ink), so it is kept in excBox (an
// own tracked draw's box, which m0bExcBefore then makes from these same bounds, op->bounds; read only with excE).
static M0B_XS_CODE uint32_t m0bTcBoundsKeep(M0bTcDraw* q, float* b, bool* plain) {
    uint32_t kind = m0bTcBounds(q, b, plain);
    q->inkKept = kind == COMPOSE_BOUNDS_ACTUAL && q->call != COMPOSE_CALL_TEXT && m0bState != nullptr;
    if (q->inkKept != 0) memcpy(q->excBox, b, sizeof(q->excBox));
    return kind;
}
// m0bTcUseInk's quick ink (m0bTcQuickDraw): a kept ink is m0bTcInkOf's ACTUAL box (its inkNone and reflect tests, then
// its division), which puts the cameras as the quick ink does where that settles the put (test_twocam_inkkept.py);
// else the quick ink as before.
static M0B_XS_CODE bool m0bTcQuickKept(M0bTc* t, const M0bTcDraw* q, uint8_t mask, float* pc) {
    const M0b* m = m0bState;
    if (q->inkKept != 0 && m != nullptr && q->inkNone == 0 && q->reflect == 0) {
        const ComposeFrame* f = &m->frame;
        pc[0] = (q->excBox[0] - f->viewX) / f->cx;
        pc[1] = (q->excBox[1] - f->viewY) / f->cy;
        pc[2] = (q->excBox[2] - f->viewX) / f->cx;
        pc[3] = (q->excBox[3] - f->viewY) / f->cy;
        return true;
    }
    return m0bTcQuickDraw(t, q, mask, pc);
}
#endif
#if M0B_TC_EXCOPT_TOP
static inline __attribute__((always_inline)) bool m0bXsSameBits(const float* a, const float* b, uint32_t n) {
    for (uint32_t k = 0; n > k; k++) {
        uint32_t u, v;
        memcpy(&u, &a[k], sizeof(u));
        memcpy(&v, &b[k], sizeof(v));
        if (u != v) return false;
    }
    return true;
}
// m0bExcSweep's grid read (CtrRenderer_m0bGrid into m->excGrid, the grid's one writer): a new generation first, so no
// box kept on an earlier grid matches a later draw, and no box waits for a record across sweeps. On the generation's
// wrap every kept box is invalidated (a dormant slot's old generation would match again), the pending one too.
static M0B_XS_CODE void m0bExcGridStep(Renderer* renderer, float* unitsX, float* unitsY, float* offX, float* offY) {
    M0b* m = m0bState;
    if (m != nullptr) {
        if (__builtin_expect(++m->excGen == 0, 0))
            for (uint32_t s = 0; M0B_EXC_MAX > s; s++) m->excKept[s].item = nullptr;
        m->excPend.item = nullptr;
    }
    CtrRenderer_m0bGrid(renderer, unitsX, unitsY, offX, offY);
}
// m0bExcSample's box on the Step's grid (m0bSpriteGridBox): an ACTUAL one on the sweep's grid waits, with its item,
// inputs and top, for the record the sample finds (m0bExcFindKeep); any other leaves nothing pending (r is not read).
static M0B_XS_CODE uint32_t m0bExcGridKeep(float* r, Renderer* renderer, const TexturePageItem* t, float x, float y, float originX,
                                           float originY, float xscale, float yscale, float angleDeg, const float* grid) {
    uint32_t kind = m0bSpriteGridBox(r, renderer, t, x, y, originX, originY, xscale, yscale, angleDeg, grid);
    M0b* m = m0bState;
    if (m != nullptr) {
        M0bExcKept* k = &m->excPend;
        if (kind != COMPOSE_BOUNDS_ACTUAL || grid != m->excGrid) {
            k->item = nullptr;
            return kind;
        }
        k->item = t;
        k->in[0] = x, k->in[1] = y, k->in[2] = originX, k->in[3] = originY, k->in[4] = xscale, k->in[5] = yscale, k->in[6] = angleDeg;
        k->top = r[1];
        k->gen = m->excGen;
    }
    return kind;
}
// m0bExcSample's record (m0bExcFind): the record's slot keeps the valid box waiting, else its kept box is invalidated
// (never a prior sample's box left valid for this one).
static M0B_XS_CODE M0bExc* m0bExcFindKeep(M0b* m, const Instance* inst, uint32_t kind, bool make) {
    M0bExc* e = m0bExcFind(m, inst, kind, make);
    if (e != nullptr) {
        M0bExcKept* k = &m->excKept[e - m->exc];
        if (m->excPend.item != nullptr) *k = m->excPend;
        else k->item = nullptr;
    }
    m->excPend.item = nullptr;
    return e;
}
// m0bTcExcursion's box of an own sprite draw on the Step's grid (m0bSpriteGridBox; it reads the top alone): the top kept
// in the slot of the drawing instance's record (its hint, read only: no record is looked up, made or dropped) when the
// kept box is of this item with these inputs' bits, on this grid (its generation). m0bSpriteGridBox on a grid is a
// function of those alone, so the top is the one it would give; any other draw has the box made, as before.
static M0B_XS_CODE uint32_t m0bTcGridTop(float* r, Renderer* renderer, const TexturePageItem* t, float x, float y, float originX,
                                         float originY, float xscale, float yscale, float angleDeg, const float* grid) {
    const M0b* m = m0bState;
    const Runner* runner = renderer->runner;
    const Instance* inst = runner != nullptr && runner->vmContext != nullptr ? runner->vmContext->currentInstance : nullptr;
    if (m != nullptr && inst != nullptr && grid == m->excGrid && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex) {
        uint32_t site = m0bRuleSiteOf(inst->siteObject, (uint32_t) inst->objectIndex);
        uint32_t kind = COMPOSE_MAX_OBJECTS > site ? Compose_motionKind(m->admission.interval, site) : 0u;
        uint32_t hint = m->excHint[((uint32_t) inst->instanceId ^ kind << 6) & (M0B_EXC_HINTS - 1u)];
        const M0bExcKept* k = hint != 0 ? &m->excKept[hint - 1u] : nullptr;
        const float in[7] = { x, y, originX, originY, xscale, yscale, angleDeg };
        if (k != nullptr && k->item == t && k->gen == m->excGen && m0bXsSameBits(k->in, in, 7)) {
            r[1] = k->top;
            return COMPOSE_BOUNDS_ACTUAL;
        }
    }
    return m0bSpriteGridBox(r, renderer, t, x, y, originX, originY, xscale, yscale, angleDeg, grid);
}
#endif

// ---[ asgember: Split G100's embers, the release form ]--------------------------------------------------------------
// The look: one continuous stream through both screens, a straight-line fade by height, every ember
// drawn at 75 %; Original keeps PC's embers (z_asgember.h). The lab form's hooks (three settings: top 56, fade 1091,
// alpha 75) were three asks' answers replaced and a decay before CtrM0b_step's end; here one link, the default draw's
// two sprite routes and one slot entry:
// - Step (Split G100 only): the AsgRoll_setSplit link below. m0bAsgStep makes that call once a Step, before the Step,
//   with whether this Step is Split's G100 (g100 && m0bBattleSplits), and again with false when it stops being so. With
//   true, z_asgstep.c's AsgStep_emberFade writes every live ember's alpha by its row (or 0.01 once it can never show
//   ink on the column again); the ember's own Step then destroys it below 0.01 (the native destroy). The selector's
//   own on state (asgRoll.enabled) keeps the answer for the Draw; a held pass runs no Step and keeps it.
// - The 75 % (this block's end): the default draw's sprite routes, which every ember draw leaves the runner through
//   before any entry of the renderer's table, multiply an ember's alpha by 75 % once while the selector is on. Every
//   way after them (the slot below, a fallen frame's full entries, a frame the cameras refused at its start, a hold's
//   recorder, which keeps the call as it came, and a held pass's replay of it) draws that alpha as given.
// - Draw: CtrAsgEmber_sprite, from the camera sprite slot's entry (CtrAsgEmber_drawSprite, before m0bTcDrawSprite). It
//   is under a hold's recorder (ctr_m0b_hold.inc: m0bhSprite keeps the call and passes it on to the entry under it)
//   and is the entry a held pass's replay calls (m0bhReplay, with the kept instance and event current), so a recorded
//   frame, its held passes and every other camera frame take the same route. With the selector on, in a live camera
//   frame of battle group 100 (not inside a full entry), an ember's draw (its object has no Draw event: the default
//   draw; never a GUI draw or a draw to a surface) whose site's rule (its creator's, else its own, and the sprite's
//   asset unless the rule is call-wide) is one INSTANCE_ROW row without a margin's offer or a stay twin, in a frame
//   with two cameras and a Top one, is numbered and counted as the ask counts it (seq, draws), its placement credited
//   as the ask would (seenAdd), and drawn under the column's two cameras: the Bottom at the
//   floor's place (PC row y at panel row y, columns 0-320) and the Top on up the column (panel row 240 + H + y, at the
//   Top camera's dx), each clipped to its panel's 240 rows (PC rows -H to -1 are behind the hinge, no row shows twice).
//   The column is drawn one of two ways, the same pieces in the same order:
//   - its own camera set (CtrDrawpath_twocamUseCustom), which stays open from one draw to the next, so a run of embers
//     sets the cameras up once (the ordered run: every draw the inner table's, in the list's order);
//   - where the draw path refuses that set, as pieces through the backend's brackets (m0bTcPieces with the column as
//     the answer, Bottom then Top), the way every moved or clipped camera answer goes. The refusal is the frame's:
//     its later embers go as pieces with no new ask of the set; the next frame asks again. It is the fast route
//     lost, so it is said and counted (M0B_TWOCAM_EMBER_SET, UNEXPECTED): the frame counted once, its cause
//     (CtrDrawpath_twocamCustomCause) said the first time it refuses in the battle, never a line an ember; the battle's
//     report says its count (M0B_TWOCAM_EMBER_SET_TOTAL, zeros too). A piece the backend cannot place is the pieces'
//     own fault, said by their pre-pass (M0B_TWOCAM_PREPASS), which sends the frame to its full entries with this
//     draw.
// - The rule (asgEmberFrame, once a camera frame and site): the frame's ember way is the column only where the rule
//   answers every draw the column replaces, as one INSTANCE_ROW row. A scene with declared margins offers a draw
//   wholly above the view the band's placement (compose.c, marginDraw) when its own placement culls it. Where place[1]
//   (an instance above line0) is the band's own placement (Compose_framePlaces), that offer gives such a draw the same
//   piece its own placement culled it from, so nothing of it shows either way and the column replaces all of it (G100:
//   place[1] is the band, one Top translate piece, on every frame; tools/analysis/test_asgember.py's real-pack case).
//   A draw answered by place[0] (an instance at or under line0) that may lie wholly above the view may have the
//   margin's answer instead: it goes the camera entry's own way, counted (the battle's total: left to the margin
//   offer, an expected refusal). A frame the rule does not fit (no rule, another kind, a stay twin, a site scoped to
//   its creator or with draw rows, under two cameras or no Top one, or an offer whose place[1] is not the band's)
//   sends that frame's embers the camera entry's own way: counted once a frame, its cause said the first time in the
//   battle (M0B_TWOCAM_EMBER_RULE, UNEXPECTED: none of them in UNDERTALE's declaration).
// - The battle's total (M0B_TWOCAM_EMBER_TAKES, at the report, for a battle where any ember met the rule, zeros too):
//   draws by the column's set and as its pieces, the camera frames by the column, the frames the rule refused (first
//   cause), the draws left to the margin offer. A timing row measures D1 only with draws by the set and 0 refused.
// - Anything else is the camera entry's own way, as before this unit, and uncounted: no Split G100 Step, another
//   object, another group, a frame that is not a live camera frame, a full entry's draw, a surface, a GUI draw.
#ifdef CTRPORT_ASG_ROLL // (the play builds' links, platform/3ds/CMakeLists.txt)
#include "z_asgember.h"
#define ASG_EMBER_TC __attribute__((noinline, section(".text.asgember")))
#define ASG_EMBER_TC_BSS __attribute__((section(".bss.asgember")))
#define ASG_EMBER_RO __attribute__((section(".rodata.asgember")))
int32_t AsgStep_emberObject(const DataWin* dw) __attribute__((weak)); // (z_asgstep.c; none without the asgstep unit)
void AsgStep_emberFade(Runner* runner, int32_t hinge) __attribute__((weak));
// (the Draw's head reads asgRoll.enabled itself: this block keeps no flag of its own)
// Why the rule sent a frame's embers the camera entry's own way (asgEmberFrame; asgEmberRuleWhys names them).
enum { ASG_RULE_SITE = 1, ASG_RULE_CAMERAS, ASG_RULE_NONE, ASG_RULE_KIND, ASG_RULE_STAY, ASG_RULE_OFFER, ASG_RULES };
static struct {
    const DataWin* dw;     // the data `object` is for
    int32_t object;        // the ember's object (AsgStep_emberObject), -1 none
    uint32_t gen, frames;  // the camera frame the rule is for (its cacheGen and n.frames; gen 0: none)
    uint32_t asset;        // the sprite asset the rule was asked with
    uint16_t site;         // the site (the creator's object, else the ember's) the rule was asked with
    uint8_t way;           // 1: the column (the rule fits), 2: the camera entry's own way
    uint8_t callWide;      // the rule reads no asset (kept for a rule that fits)
    uint8_t why;           // way 2 by the rule: its cause (ASG_RULE_*); 0 for a frame the rule fits
    uint8_t offers;        // the rule's margin offer (its place[1] the band's): place[0]'s draws may be the margin's
    uint8_t place[2];      // the rule's placements: an instance row at or under line0, else above it
    float line0, viewY;    // the rule's line and the frame's view top (room units)
    TwoCamCamera column[2]; // Bottom, then Top
    uint32_t setGen, setFrames; // the camera frame whose column set was asked (gen 0: none)
    uint8_t setRefused;         // 1: the draw path refused that frame's set (its later embers go as pieces)
    uint8_t firstWhy;           // the battle's first refusal's cause (CtrDrawpath_twocamCustomCause)
    int32_t firstFrame;         // and its game frame
    // The default draw's route in its call (asgEmberStockOn/TrackpadOn): the ember it found (asgEmberOf), nullptr for
    // none, so Neon-H's ember rule (CtrAsgEmber_nxWay) takes that answer instead of asking again; drawOn 0 outside it.
    const Instance* drawInst;
    uint8_t drawOn;
    uint8_t colTag; // Neon-H's tag for the column's set at the last take (0: none), checked against its slot each take
    // The battle's counts (CtrAsgEmber_report): camera frames whose embers took the column, those whose set was
    // refused, and the causes said (bit: the cause & 31); the draws by the set and as pieces; the frames the rule
    // refused, their first cause and its game frame, the causes said; the draws left to the margin offer; and every
    // ember draw that met the rule (the total is said when it is not 0).
    uint32_t columnFrames, refusedFrames, whysSaid;
    uint32_t takes, pieceDraws, seen, marginDraws;
    uint32_t ruleGen, ruleFrames, ruleCount, rulesSaid; // ruleGen/ruleFrames: the camera frame last counted
    uint8_t ruleFirstWhy;
    int32_t ruleFirstFrame;
} asgEmber ASG_EMBER_TC_BSS;

// The frame's ember way for this site and asset: the rule (as the full ask's TwoCamSpec_draw places an instance row:
// Compose_specRule of the frame and the draw's site) and the column (the frame's Top camera's dx).
static ASG_EMBER_TC void asgEmberFrame(const M0bTc* t, const M0b* m, uint32_t own, uint16_t siteObject, uint32_t asset) {
    asgEmber.gen = t->cacheGen;
    asgEmber.frames = t->n.frames;
    asgEmber.asset = asset;
    asgEmber.site = siteObject;
    asgEmber.way = 2;
    asgEmber.why = ASG_RULE_SITE;
    asgEmber.offers = 0;
    asgEmber.callWide = 0;
    if (own >= COMPOSE_MAX_OBJECTS || (m->creates && (m->scoped[own / 32u] >> (own % 32u) & 1u) != 0) ||
        (m->sited[own / 32u] >> (own % 32u) & 1u) != 0)
        return;
    asgEmber.why = ASG_RULE_CAMERAS;
    const uint32_t cams = t->pair.count > TWOCAM_MAX ? TWOCAM_MAX : t->pair.count;
    int32_t top = -1;
    for (uint32_t i = 0; cams > i && 0 > top; i++)
        if (t->pair.cam[i].on && t->pair.cam[i].panel == TWOCAM_PANEL_TOP) top = (int32_t) i;
    if (2u > cams || 0 > top) return;
    const ComposeSite site = { siteObject, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, (int32_t) asset };
    ComposeSpecRule cr;
    asgEmber.why = ASG_RULE_NONE;
    if (!Compose_specRule(&m->frame, &site, &cr)) return;
    asgEmber.why = cr.kind != COMPOSE_SPEC_RULE_INSTANCE_ROW ? ASG_RULE_KIND : cr.stay != 0 ? ASG_RULE_STAY : 0u;
    if (asgEmber.why != 0) return;
    if (cr.offers != 0) {
        uint32_t places = 0;
        Compose_framePlaces(&m->frame, &places);
        asgEmber.why = ASG_RULE_OFFER;
        if ((places & COMPOSE_PLACES_MARGIN) == 0 || COMPOSE_PLACES_MARGIN_PLACE(places) != cr.place[1]) return;
        asgEmber.why = 0;
        asgEmber.offers = 1;
    }
    asgEmber.viewY = m->frame.viewY;
    asgEmber.callWide = cr.callWide;
    asgEmber.place[0] = cr.place[0];
    asgEmber.place[1] = cr.place[1];
    asgEmber.line0 = cr.line0;
    TwoCamCamera* c = asgEmber.column;
    c[0].on = c[1].on = 1;
    c[0].panel = TWOCAM_PANEL_BOTTOM; // the floor's place
    c[0].dx = c[0].dy = 0;
    c[0].clip[0] = c[0].clip[1] = 0;
    c[0].clip[2] = 320;
    c[0].clip[3] = 240;
    c[1].panel = TWOCAM_PANEL_TOP; // on up the column, at the Top camera's dx
    c[1].dx = t->pair.cam[top].dx;
    c[1].dy = (int16_t) (240 + CtrBattlesplit_hingeRows());
    c[1].clip[0] = c[1].dx;
    c[1].clip[1] = 0;
    c[1].clip[2] = (int16_t) (c[1].dx + 320);
    c[1].clip[3] = 240;
    asgEmber.way = 1;
}

// The column as pieces (the set refused): the column's cameras as the answer's moved and clipped cameras 0 and 1, so
// m0bTcPieces makes the same two pieces in the same order; the ways after it are M0B_TC_GO's. `a` is the drawn alpha.
static ASG_EMBER_TC void asgEmberPieces(M0bTc* t, Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                        float ang, uint32_t color, float a) {
    TwoCamDrawAnswer col;
    memset(&col, 0, sizeof col);
    col.mask = col.moved = col.clipped = 3u;
    memset(col.alpha, 255, sizeof col.alpha);
    for (uint32_t i = 0; 2u > i; i++) {
        const TwoCamCamera* c = &asgEmber.column[i];
        col.panel[i] = c->panel;
        col.dx[i] = c->dx;
        col.dy[i] = c->dy;
        memcpy(col.clip[i], c->clip, sizeof col.clip[i]);
    }
    col.reserved2[1] = 0xFFu;
    M0bTcDraw q = M0B_TC_Q(r, COMPOSE_CALL_SPRITE, tpag, x, y, a, 1);
    q.kind = 1, q.g[0] = ox, q.g[1] = oy, q.g[2] = xs, q.g[3] = ys, q.g[4] = ang;
    float a_ = a;
    switch (m0bTcPieces(t, &q, &col, 3u, 0, false)) {
    case M0B_TC_ONCE:
        BS_IN->drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, a_);
        m0bTcShut(&q);
        return;
    case M0B_TC_PIECES:
        while (m0bTcNext(&q, a, &a_)) BS_IN->drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, a_);
        return;
    case M0B_TC_FULL:
        m0bTcFullBegin(t, &q);
        t->full.drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, a);
        m0bTcFullEnd(t);
        return;
    default:
        return;
    }
}

// A refusal's cause: twocam.h's TWOCAM_CUSTOM_*, else the put's CTR_PLACE_NO_* reason (0: none), named as
// m0bRefusalNames names it (asgember_draw_host.c's names case holds the two lists equal). The block keeps its own copy
// in its own section: a reference to m0bRefusalNames from here reorders the composer's .rodata and moves .text_m0b.
static const char asgEmberWhys[5][40] ASG_EMBER_RO = { "none", "a batch still open", "the path's frame state",
                                                       "a put in the top panel's side columns", "no camera with a pixel" };
static const char asgEmberPutWhys[CTR_PLACE_REASONS - CTR_PLACE_NO_GROUP][10] ASG_EMBER_RO = {
    "group", "transform", "x", "y", "clip", "ink", "alpha", "fill", "replay", "op", "state" };
_Static_assert(CTR_PLACE_REASONS - CTR_PLACE_NO_GROUP == 11, "a put reason without its name (asgEmberPutWhys)");
static ASG_EMBER_TC const char* asgEmberWhy(uint32_t why) {
    if (why >= CTR_PLACE_NO_GROUP && CTR_PLACE_REASONS > why) return asgEmberPutWhys[why - CTR_PLACE_NO_GROUP];
    return asgEmberWhys[why <= TWOCAM_CUSTOM_EMPTY ? why : 0u];
}
static const char asgEmberRuleWhys[ASG_RULES][40] ASG_EMBER_RO = {
    "none", "a site scoped or with draw rows", "under two cameras or no Top one", "no rule", "not one instance row",
    "a stay twin", "a margin offer off the band" };
_Static_assert(ASG_RULE_SITE == 1 && ASG_RULE_OFFER == 6 && ASG_RULES == 7, "a rule cause without its name (asgEmberRuleWhys)");

// Whether no ink of this sprite draw can be wholly above the view (so no margin offer can answer it): every pixel of
// the frame (the texture item's bounding box, about its origin, any angle, the larger scale) is within (dx + dy) * s
// of the draw's point, and its box's bottom is no higher than its lowest pixel.
static ASG_EMBER_TC bool asgEmberUnderTop(const DataWin* dw, int32_t tpag, float y, float ox, float oy, float xs, float ys) {
    if (0 > tpag || (uint32_t) tpag >= dw->tpag.count) return false;
    const TexturePageItem* it = &dw->tpag.items[tpag];
    const float w = (float) it->boundingWidth, h = (float) it->boundingHeight;
    const float ax = ox < 0.0f ? -ox : ox, bx = w - ox < 0.0f ? ox - w : w - ox;
    const float ay = oy < 0.0f ? -oy : oy, by = h - oy < 0.0f ? oy - h : h - oy;
    const float sx = xs < 0.0f ? -xs : xs, sy = ys < 0.0f ? -ys : ys;
    const float reach = ((ax > bx ? ax : bx) + (ay > by ? ay : by)) * (sx > sy ? sx : sy);
    return y - reach > asgEmber.viewY;
}

// The block's lines are said out of line by source/z_asgembertc.c (their T1 codes are that file's): a T1 use here
// would take local-static numbers from this file's camera code and reorder its pool.
void CtrAsgEmber_sayRefused(int room, int group, const char* why, unsigned frames, int frame);
void CtrAsgEmber_sayTotal(int room, int group, unsigned frames, unsigned refused, const char* why, int frame);
void CtrAsgEmber_sayRule(int room, int group, const char* why, unsigned frames, int frame);
void CtrAsgEmber_sayTakes(int room, int group, unsigned takes, unsigned pieces, unsigned frames, unsigned ruled, const char* why,
                          int frame, unsigned margin);

// The frame's embers sent the camera entry's own way by the rule (M0B_TWOCAM_EMBER_RULE, UNEXPECTED): the frame counted
// once, its cause said the first time that cause refuses in the battle, with the battle's count so far.
static ASG_EMBER_TC void asgEmberRuled(const M0bTc* t) {
    if (asgEmber.ruleGen == t->cacheGen && asgEmber.ruleFrames == t->n.frames) return;
    asgEmber.ruleGen = t->cacheGen;
    asgEmber.ruleFrames = t->n.frames;
    const uint32_t why = asgEmber.why < ASG_RULES ? asgEmber.why : 0u;
    if (asgEmber.ruleCount++ == 0) {
        asgEmber.ruleFirstWhy = (uint8_t) why;
        asgEmber.ruleFirstFrame = (int32_t) m0bGameFrame();
    }
    if ((asgEmber.rulesSaid >> why & 1u) != 0) return;
    asgEmber.rulesSaid |= 1u << why;
    CtrAsgEmber_sayRule((int) t->room, (int) t->group, asgEmberRuleWhys[why], (unsigned) asgEmber.ruleCount, (int) m0bGameFrame());
}

// The frame's column set refused (M0B_TWOCAM_EMBER_SET, UNEXPECTED: D1's fast route lost, its embers drawn as the
// column's pieces): the frame counted (once: its later embers ask nothing), its cause said the first time that cause
// refuses in the battle, with the battle's count so far.
static ASG_EMBER_TC void asgEmberRefused(const M0bTc* t, uint32_t why) {
    if (asgEmber.refusedFrames++ == 0) {
        asgEmber.firstWhy = (uint8_t) why;
        asgEmber.firstFrame = (int32_t) m0bGameFrame();
    }
    const uint32_t bit = 1u << (why & 31u);
    if ((asgEmber.whysSaid & bit) != 0) return;
    asgEmber.whysSaid |= bit;
    CtrAsgEmber_sayRefused((int) t->room, (int) t->group, asgEmberWhy(why), (unsigned) asgEmber.refusedFrames, (int) m0bGameFrame());
}

// The Split G100 ember a sprite call draws, or nullptr: the selector's runner's current instance, of the ember's object,
// in its own Draw event (never a GUI draw), to the application image, on the battle display's renderer while the Split
// routes its draws (the renderer's table is the split's outer table).
static ASG_EMBER_TC const Instance* asgEmberOf(Renderer* r) {
    const Bs* const bs = bsState.bs;
    const Runner* runner = r->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    if (asgRoll.owner != runner || inst == nullptr || bs == nullptr || r != bs->renderer || r->vtable != &bs->outer) return nullptr;
    const DataWin* dw = r->dataWin;
    if (__builtin_expect(asgEmber.dw != dw, 0)) {
        asgEmber.dw = dw;
        asgEmber.object = AsgStep_emberObject != nullptr ? AsgStep_emberObject(dw) : -1;
        asgEmber.gen = 0;
    }
    if (inst->objectIndex != asgEmber.object || 0 > asgEmber.object || vm->currentEventType != EVENT_DRAW ||
        vm->currentEventSubtype == 64 || vm->currentEventSubtype == 74 || vm->currentEventSubtype == 75)
        return nullptr;
    if (!CtrRenderer_bsAppBound(r)) return nullptr; // (a surface's draw: the entry counts it)
    return inst;
}

// Whether the column drew this camera sprite entry's call (a Split G100 ember's); false, having drawn nothing, for the
// entry's own way. The arguments are the entry's (the G20 item already taken); an ember's alpha is already look A's 75 %
// (the default draw's route below took it once, before any entry), and a held pass replays the call as it was kept.
bool CtrAsgEmber_sprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang, uint32_t color,
                        float alpha) ASG_EMBER_TC;
bool CtrAsgEmber_sprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float ang, uint32_t color,
                        float alpha) {
    M0bTc* const t = m0bTc;
    M0b* const m = m0bState;
    const Instance* const inst = asgEmberOf(r);
    if (inst == nullptr) return false; // (another runner's draw or object, or not an ember's own draw: the entry's way)
    const DataWin* dw = r->dataWin;
    if (t == nullptr || m == nullptr || t->live == 0 || t->inFull != 0 || t->group != 100) return false; // (the entry's own way)
    const uint32_t own = (uint32_t) inst->objectIndex;
    const uint16_t siteObject = (uint16_t) m0bRuleSiteOf(inst->siteObject, own);
    const uint32_t asset = m->sprites == nullptr || 0 > tpag || (uint32_t) tpag >= m->spriteItems || m->sprites[tpag] >= M0B_TWO_SPRITES
                               ? ~0u : m->sprites[tpag];
    // The rule's key: the frame and the site, and the asset unless the rule fits and is call-wide (a rule that does not
    // fit is asked again for another asset).
    if (asgEmber.gen != t->cacheGen || asgEmber.frames != t->n.frames || asgEmber.site != siteObject ||
        (asgEmber.asset != asset && (asgEmber.way != 1 || asgEmber.callWide == 0)))
        asgEmberFrame(t, m, own, siteObject, asset);
    asgEmber.seen++;
    if (asgEmber.way != 1) {
        asgEmberRuled(t);
        return false;
    }
    // An instance at or under line0 (place[0]) whose draw may lie wholly above the view: the margin may answer it.
    if (asgEmber.offers != 0 && (float) inst->y >= asgEmber.line0 && !asgEmberUnderTop(dw, tpag, y, ox, oy, xs, ys)) {
        asgEmber.marginDraws++;
        return false;
    }
    t->seq++;
    t->n.draws++;
    t->seenAdd[(float) inst->y >= asgEmber.line0 ? asgEmber.place[0] : asgEmber.place[1]]++;
    t->seenDirty = 1;
    if (asgEmber.setGen != t->cacheGen || asgEmber.setFrames != t->n.frames) { // (the frame's first ember by the column)
        asgEmber.setGen = t->cacheGen;
        asgEmber.setFrames = t->n.frames;
        asgEmber.setRefused = 0;
        asgEmber.columnFrames++;
    }
    if (asgEmber.setRefused == 0) {
        if (CtrDrawpath_twocamUseCustom(r, asgEmber.column, 2, 0, nullptr)) {
            BS_IN->drawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
            asgEmber.takes++;
            return true;
        }
        asgEmber.setRefused = 1;
        asgEmberRefused(t, CtrDrawpath_twocamCustomCause(r, asgEmber.column, 2, 0, nullptr));
    }
    asgEmberPieces(t, r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
    asgEmber.pieceDraws++;
    return true;
}

// The battle's embers, at the report's count clear after its epoch lines (z_asgembertc.c's CtrAsgEmber_countsClear):
// M0B_TWOCAM_EMBER_SET_TOTAL for a battle whose embers took the column, zeros too, so a timing row tells D1's set
// (0 refused) from the pieces' way; M0B_TWOCAM_EMBER_TAKES for a battle where any ember met the rule, zeros too, so a
// row tells embers by the column from embers the rule left to the camera entry; the counts then restart.
void CtrAsgEmber_report(void) ASG_EMBER_TC;
void CtrAsgEmber_report(void) {
    const M0bTc* const t = m0bTc;
    if (asgEmber.columnFrames != 0 && t != nullptr)
        CtrAsgEmber_sayTotal((int) t->room, (int) t->group, (unsigned) asgEmber.columnFrames, (unsigned) asgEmber.refusedFrames,
                             asgEmberWhy(asgEmber.refusedFrames != 0 ? asgEmber.firstWhy : 0u),
                             asgEmber.refusedFrames != 0 ? (int) asgEmber.firstFrame : -1);
    if (asgEmber.seen != 0 && t != nullptr)
        CtrAsgEmber_sayTakes((int) t->room, (int) t->group, (unsigned) asgEmber.takes, (unsigned) asgEmber.pieceDraws,
                             (unsigned) asgEmber.columnFrames, (unsigned) asgEmber.ruleCount,
                             asgEmberRuleWhys[asgEmber.ruleCount != 0 ? asgEmber.ruleFirstWhy : 0u],
                             asgEmber.ruleCount != 0 ? (int) asgEmber.ruleFirstFrame : -1, (unsigned) asgEmber.marginDraws);
    asgEmber.columnFrames = asgEmber.refusedFrames = asgEmber.whysSaid = 0;
    asgEmber.takes = asgEmber.pieceDraws = asgEmber.seen = asgEmber.marginDraws = 0;
    asgEmber.ruleCount = asgEmber.rulesSaid = asgEmber.ruleGen = 0;
    // The report restarts t->n.frames; Neon-X can keep cacheGen across that boundary.
    asgEmber.gen = asgEmber.setGen = 0;
}

// The embers under Neon-X (ctr_neonx_m0b.inc's NX_OR_ASG_EMBER): Neon-X's sprite entry takes the camera slot,
// so a Split G100 ember reaches the column through Neon-X's object rule instead of CtrAsgEmber_drawSprite. The decision
// is CtrAsgEmber_sprite's, made in the same order on the same state, without drawing or counting (nxWay); the count is
// made once the draw's outcome is final (nxCount), so a draw Neon-X hands to its fallback (the slot's previous entry,
// CtrAsgEmber_drawSprite, which counts it itself) is never counted twice. Neon-X counted seq and draws already.
enum { ASG_NX_NONE = 0, ASG_NX_TAKE, ASG_NX_RULED, ASG_NX_MARGIN };
static const Instance* asgEmberNxInst ASG_EMBER_TC_BSS; // the instance nxWay decided for (nxCount's)
uint32_t CtrAsgEmber_nxWay(Renderer* r, int32_t tpag, float y, float ox, float oy, float xs, float ys,
                           const TwoCamCamera** column) ASG_EMBER_TC;
uint32_t CtrAsgEmber_nxWay(Renderer* r, int32_t tpag, float y, float ox, float oy, float xs, float ys,
                           const TwoCamCamera** column) {
    if (!ASG_EMBER_ON()) return ASG_NX_NONE;
    M0bTc* const t = m0bTc;
    M0b* const m = m0bState;
    const Instance* const inst = asgEmber.drawOn != 0 ? asgEmber.drawInst : asgEmberOf(r); // (the route's own answer)
    if (inst == nullptr || t == nullptr || m == nullptr || t->live == 0 || t->inFull != 0 || t->group != 100) return ASG_NX_NONE;
    const uint32_t own = (uint32_t) inst->objectIndex;
    const uint16_t siteObject = (uint16_t) m0bRuleSiteOf(inst->siteObject, own);
    const uint32_t asset = m->sprites == nullptr || 0 > tpag || (uint32_t) tpag >= m->spriteItems || m->sprites[tpag] >= M0B_TWO_SPRITES
                               ? ~0u : m->sprites[tpag];
    if (asgEmber.gen != t->cacheGen || asgEmber.frames != t->n.frames || asgEmber.site != siteObject ||
        (asgEmber.asset != asset && (asgEmber.way != 1 || asgEmber.callWide == 0)))
        asgEmberFrame(t, m, own, siteObject, asset);
    asgEmberNxInst = inst;
    if (asgEmber.way != 1) return ASG_NX_RULED;
    if (asgEmber.offers != 0 && (float) inst->y >= asgEmber.line0 && !asgEmberUnderTop(r->dataWin, tpag, y, ox, oy, xs, ys))
        return ASG_NX_MARGIN;
    *column = asgEmber.column;
    return ASG_NX_TAKE;
}
void CtrAsgEmber_nxCount(uint32_t way) ASG_EMBER_TC;
void CtrAsgEmber_nxCount(uint32_t way) {
    M0bTc* const t = m0bTc;
    const Instance* const inst = asgEmberNxInst;
    if (way == ASG_NX_NONE || t == nullptr || inst == nullptr) return;
    asgEmber.seen++;
    if (way == ASG_NX_RULED) {
        asgEmberRuled(t);
        return;
    }
    if (way == ASG_NX_MARGIN) {
        asgEmber.marginDraws++;
        return;
    }
    t->seenAdd[(float) inst->y >= asgEmber.line0 ? asgEmber.place[0] : asgEmber.place[1]]++;
    t->seenDirty = 1;
    if (asgEmber.setGen != t->cacheGen || asgEmber.setFrames != t->n.frames) { // (the frame's first ember by the column)
        asgEmber.setGen = t->cacheGen;
        asgEmber.setFrames = t->n.frames;
        asgEmber.setRefused = 0;
        asgEmber.columnFrames++;
    }
    asgEmber.takes++;
}

// The camera sprite slot's entry (m0bTcFrame puts it in the slot; the hold's recorder and replay and the front tests
// name it): a Split G100 ember's draw by the column, else the camera entry. The selector's on state (asgRoll.enabled)
// is the only test a non-G100 draw meets; group 100 has no G20 item, so the ember sees the entry's arguments.
static ASG_EMBER_TC void CtrAsgEmber_drawSprite(Renderer* r, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                                float ang, uint32_t color, float alpha) {
    if (__builtin_expect(ASG_EMBER_ON(), 0) && CtrAsgEmber_sprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha)) return;
    m0bTcDrawSprite(r, tpag, x, y, ox, oy, xs, ys, ang, color, alpha);
}

// The embers' 75 % at the one producer of every ember draw: embers have no Draw event, so
// each is the runner's default draw, and on the 3DS every default draw's sprite call leaves drawSelfLook through
// runner.c's drawSelfSprite word, which drawRoomSpriteRoute sets at each room draw to CtrBattletouch_drawStockSprite, or
// to CtrBattletouch_drawTrackpadSprite while battletouch's ghost has an owner. The camera play builds link both
// literals to these routes (--wrap); every entry after them (the camera slot, a fallen frame's full entries, the
// composer's fast and heat entries of a frame the cameras refused at its start, the hold's recorder) and a held pass's
// replay of the kept call see the alpha already taken, once. A plain run never takes a scaled ember: CtrUtk_plainReady
// compares the alpha bits that reached the renderer with the instance's. Off (the selector off: every other fight,
// Original, another runner): one load and test, then the stock route as a tail call; on, the ember test is out of line.
void __real_CtrBattletouch_drawStockSprite(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                           float angle, uint32_t colour, float alpha);
void __real_CtrBattletouch_drawTrackpadSprite(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                              float angle, uint32_t colour, float alpha);
// The route's ember answer is kept for its call (asgEmber.drawInst), so Neon-H's ember rule reads it instead of asking
// asgEmberOf again: the same renderer, runner and instance are current for the whole call, which draws only this one.
static ASG_EMBER_TC void asgEmberStockOn(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                         float angle, uint32_t colour, float alpha) {
    const Instance* const inst = asgEmberOf(r);
    if (inst != nullptr) alpha *= ASG_EMBER_ALPHA;
    asgEmber.drawInst = inst;
    asgEmber.drawOn = 1;
    __real_CtrBattletouch_drawStockSprite(r, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
    asgEmber.drawOn = 0;
}
static ASG_EMBER_TC void asgEmberTrackpadOn(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                            float angle, uint32_t colour, float alpha) {
    const Instance* const inst = asgEmberOf(r);
    if (inst != nullptr) alpha *= ASG_EMBER_ALPHA;
    asgEmber.drawInst = inst;
    asgEmber.drawOn = 1;
    __real_CtrBattletouch_drawTrackpadSprite(r, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
    asgEmber.drawOn = 0;
}
void __wrap_CtrBattletouch_drawStockSprite(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                           float angle, uint32_t colour, float alpha) ASG_EMBER_TC;
void __wrap_CtrBattletouch_drawStockSprite(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                           float angle, uint32_t colour, float alpha) {
    if (__builtin_expect(ASG_EMBER_ON(), 0)) return asgEmberStockOn(r, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
#ifdef COMPOSE_G45_RAIN
    // The default Draw producer supplies one pose to both cameras and the recorder.
    if (__builtin_expect(g45RainDrawFrame >= 0, 0)) y = m0bG45RainNativeY(r, y);
#endif
    __real_CtrBattletouch_drawStockSprite(r, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
}
void __wrap_CtrBattletouch_drawTrackpadSprite(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                              float angle, uint32_t colour, float alpha) ASG_EMBER_TC;
void __wrap_CtrBattletouch_drawTrackpadSprite(Renderer* r, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                                              float angle, uint32_t colour, float alpha) {
    if (__builtin_expect(ASG_EMBER_ON(), 0)) return asgEmberTrackpadOn(r, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
#ifdef COMPOSE_G45_RAIN
    if (__builtin_expect(g45RainDrawFrame >= 0, 0)) y = m0bG45RainNativeY(r, y);
#endif
    __real_CtrBattletouch_drawTrackpadSprite(r, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
}

void __real_AsgRoll_setSplit(Runner* runner, bool enabled);
void __wrap_AsgRoll_setSplit(Runner* runner, bool enabled) ASG_EMBER_TC;
// The link: the selector's own call, then the fade while the selector is on for this runner. The selector
// (engine/src/play/asg_roll.c) is on from a true call that bound its sites until a false call, a room entry, a restart
// or a detach (its CtrPlay links, with no call of this link), and the slot's entry asks asgRoll.enabled itself, so no
// camera sprite call enters CtrAsgEmber_sprite once it is off; the helper refuses another runner's draw. Data whose
// sites the selector does not bind (ASG_ROLL_SITE) keep PC's embers.
void __wrap_AsgRoll_setSplit(Runner* runner, bool enabled) {
    __real_AsgRoll_setSplit(runner, enabled);
    if (asgRoll.owner == runner && ASG_EMBER_ON() && AsgStep_emberFade != nullptr) AsgStep_emberFade(runner, CtrBattlesplit_hingeRows());
}
#endif

// ---[ starlever: the pieces' ink; appended: .text_starlever ]--------------------------------------------------------
// Asriel G255 Split at the stock cap of 3 seats the strips' planes, so its Star Blazing stars are asked the whole way and
// drawn as pieces of their own, each asking DrawPC for its box twice: once for the ask's operands, once for the pieces'
// ink. The function here is reached by the one call m0bTcDrawOf makes of it (late-order.json's post_camera_area
// "starlever"); it is no switch.

// m0bTcDrawOf's ink (CtrPlaceDraw.ink and .bounds, which dpWhereAt reads): m0bTcInkOf's answer. A record that kept its
// ink (inkKept: the ACTUAL box m0bTcBoundsKeep took for the ask's operands, excBox) gives that box divided as m0bTcInkOf
// divides it, after m0bTcInkOf's own tests (no state, inkNone, reflect), which read the record as it now stands: the box
// m0bTcInkOf makes is m0bTcBounds of the same draw, and nothing that reads changes after the ask (the geometry is fixed
// once m0bTcSite has made the site, the ask's keep is its last m0bTcBounds, excBox is written nowhere else, and the
// frame, the world and the renderer state DrawPC reads are the same within the draw). m0bTcInkOf's box leaves one thing
// behind: a sprite's or a part's box clears m0bPendLast (m0bSpriteBox, m0bPartBox; an ACTUAL box numbers none), and so
// does this. m0bTcQuickKept's test, for the pieces' record; anything else is m0bTcInkOf's own answer.
static M0B_SL_CODE uint32_t m0bTcDrawInk(const M0bTcDraw* q, float* pc) {
    const M0b* m = m0bState;
    if (m != nullptr && q->inkKept != 0 && q->inkNone == 0 && q->reflect == 0) {
        const ComposeFrame* f = &m->frame;
        pc[0] = (q->excBox[0] - f->viewX) / f->cx;
        pc[1] = (q->excBox[1] - f->viewY) / f->cy;
        pc[2] = (q->excBox[2] - f->viewX) / f->cx;
        pc[3] = (q->excBox[3] - f->viewY) / f->cy;
        if (q->kind == M0B_TC_G_SPRITE || q->kind == M0B_TC_G_PART) m0bPendLast = 0;
        return 15;
    }
    return m0bTcInkOf(q, pc);
}

#if defined(UTK_PLAIN_RUNS) && defined(ENABLE_WAD16) && !defined(CTRPORT_DRAWCHECK)
// ---[ Monster dust's wide runs on the cameras (G92's death melt) ]---
// runner.c's utswDrawSpan takes a wide run (a subimage's pixels each at its own stretch: origdust) where nothing routes
// the runs (CtrBattlesplit_plainRuns), which is never a camera frame. There, dust whose stretches change from pixel to
// pixel went as runs of one stretch: nearly every pixel armed and drawn the full way. In a camera frame whose entries
// are in front (CtrM0b_twocamWide) the span takes the wide run too, and its later pixels come here: m0bTcBatchDraw's
// way, each position asked (m0bTcBatchH3's ask where H3 is in force) and inked at its own stretch, the kept draw's
// xscale and the draw instance's image_xscale set to it. No position's answer is taken from another's. Each group is
// drawn under its set by CtrUtk_plainBatchWide. The positions drawn from the first; utswDrawSpan draws the next one the
// full way and ends the run, as it does after a CtrUtk_plainBatchWide stop in Original.
// Not where a capture needs each pixel's own draw, which the existing per-position way makes: a drawcheck build (its
// records are each draw's, by its instance; compiled out, as the strips front is, and runner.c makes no such run) and
// the logical recorder while it records (its ops are the game's drawSprite calls; CtrBattlesplit_plainRuns declines
// Original's wide runs then too). Asked before the run is armed and again before each batch.
bool CtrM0b_twocamWide(Renderer* renderer);
int32_t CtrM0b_twocamWideBatch(Renderer* renderer, const float* xy, const float* xs, int32_t n, Instance* one);
int32_t CtrUtk_plainBatchWide(Renderer* renderer, const float* xy, const float* xs, int32_t n);
M0B_TC_CODE bool CtrM0b_twocamWide(Renderer* renderer) {
#ifdef CTRPORT_M0REC
    if (M0Rec_active()) return false;
#endif
    return m0bTcOn != 0 && m0bTcIsLive() && m0bTcFront(renderer, bsState.bs) && CtrRenderer_bsAppBound(renderer);
}
// Position i's answer, asked with its own stretch (m0bTcRunMask's ask, or m0bTcRunAskH3's), its credit's place in place.
static M0B_TC_CODE void m0bTcWideAsk(M0bTc* t, Renderer* r, Instance* one, int32_t tpag, float* f, const float* xy, const float* xs, int32_t i,
                                     bool h3, M0bTcRunRes* res) {
    f[2] = xs[i];
    one->imageXscale = xs[i];
    if (h3) {
        m0bTcRunAskH3(t, r, one, tpag, f, xy[2 * i], xy[2 * i + 1], res);
        if ((res->keep & 4u) == 0) res->place = 0xFFu; // (m0bTcBatchH3's credit: a placement only where the ask kept one)
        return;
    }
    uint8_t pl;
    res->customN = 0;
    res->keep = 0;
    res->mask = m0bTcRunMask(t, r, one, tpag, f, xy[2 * i], xy[2 * i + 1], &pl);
    res->kind = res->mask != 0 ? 1u : 0u;
    res->place = pl;
}
// m0bTcRunGroup for positions [s, e) of the one draw instance, each inked at its own stretch.
static M0B_TC_CODE int32_t m0bTcWideGroup(M0bTc* t, Renderer* r, uint8_t mask, const TwoCamCamera* cams, uint32_t cn, bool sided, const float* xy,
                                          const float* xs, int32_t s, int32_t e, const Instance* one, int32_t tpag, float* f, uint32_t* ink,
                                          float* pc) {
    CtrTcqMemo memo;
    memo.live = 0;
    t->qmemo = &memo;
    t->n.inkDraws++;
    f[2] = xs[s];
    *ink = m0bTcPosInk(t, r, one, tpag, f, xy[2 * s], xy[2 * s + 1], pc, mask, cams, cn);
    int32_t g = s + 1;
    if (*ink != 0) {
        sided = sided && (cams != nullptr ? cn == 1 : (mask & (mask - 1u)) == 0);
        uint8_t in0 = sided ? m0bTcRunIn(r, mask, cams, cn, pc) : 0;
        for (; e > g; g++) {
            float q[4];
            f[2] = xs[g];
            if (m0bTcPosInk(t, r, one, tpag, f, xy[2 * g], xy[2 * g + 1], q, mask, cams, cn) == 0) break;
            if (sided && m0bTcRunIn(r, mask, cams, cn, q) != in0) break;
            pc[0] = q[0] < pc[0] ? q[0] : pc[0];
            pc[1] = q[1] < pc[1] ? q[1] : pc[1];
            pc[2] = q[2] > pc[2] ? q[2] : pc[2];
            pc[3] = q[3] > pc[3] ? q[3] : pc[3];
        }
    }
    t->qmemo = nullptr;
    return g;
}
// runner.c's utswWideBatch, only where CtrM0b_twocamWide holds: the positions drawn here from the first (n > 0, one the
// span's draw instance). Asked and drawn under EVENT_DRAW, as m0bTcBatch makes them; the caller's type and the
// instance's stretch come back on the one way out.
M0B_TC_CODE int32_t CtrM0b_twocamWideBatch(Renderer* renderer, const float* xy, const float* xs, int32_t n, Instance* one) {
    M0bTc* t = m0bTc;
    float f[5];
    int32_t tpag = CtrUtk_bsRunDraw11f(f);
    if (m0bNapstaItem(m0bState, M0B_NAPSTA_OBJECT, tpag) != tpag) return 0; // (the ghost's item: each position the sprite entry's)
    VMContext* vm = renderer->runner->vmContext;
    const int32_t wasType = vm->currentEventType;
    vm->currentEventType = EVENT_DRAW;
    const float xs0 = one->imageXscale;
    const bool hook = t->pair.drawHookOn != 0;
    const bool h3 = hook && M0B_TC_H3;
    const bool sided = m0bTcSided(renderer);
    M0bTcRunRes cur, next = { 0 };
    bool haveNext = false;
    int32_t i = 0;
    while (n > i) {
        if (haveNext) cur = next;
        else m0bTcWideAsk(t, renderer, one, tpag, f, xy, xs, i, h3, &cur);
        haveNext = false;
        if (cur.kind == 0) break;
        // (S1: each asked position's placement, credited only for the positions drawn; a full table ends the span)
        M0bTcOwe owe;
        owe.n = 0;
        m0bTcOweAdd(&owe, cur.place, M0B_TC_OWE_ASK, 1);
        const int32_t i0 = i;
        int32_t j = hook ? i + 1 : n;
        for (; n > j; j++) {
            m0bTcWideAsk(t, renderer, one, tpag, f, xy, xs, j, h3, &next);
            if (!m0bTcRunSame(&cur, &next) || !m0bTcOweAdd(&owe, next.place, M0B_TC_OWE_ASK, 1)) {
                haveNext = true; // (the span ends before j, whose answer is the next span's)
                break;
            }
        }
        // The span's groups, each under its set (m0bTcBatchH3's).
        const TwoCamCamera* cams = cur.kind == 1 ? nullptr : cur.custom;
        const uint32_t cn = cur.kind == 1 ? 0u : cur.customN;
        const bool dual = m0bTcRunDual(t, renderer, cur.mask, cams, cn);
        bool stop = false;
        while (j > i) {
            uint32_t ink = 0;
            float pc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            int32_t e = dual ? m0bTcWideGroup(t, renderer, cur.mask, cams, cn, sided, xy, xs, i, j, one, tpag, f, &ink, pc) : j;
            if (!m0bTcRunOpen(renderer, cur.mask, cams, cn, ink, pc)) {
                if (h3) t->n.h3Refused++;
                stop = true;
                break;
            }
            int32_t drew = CtrUtk_plainBatchWide(renderer, &xy[2 * i], &xs[i], e - i);
            t->seq += (uint32_t) drew;
            if (drew > 0) {
                m0bTcOwePay(t, &owe, (uint32_t) (i - i0), (uint32_t) drew, cur.kind);
                if (cur.kind == 2) t->n.batchCustom += (uint32_t) drew;
                m0bTcCam(t, cur.mask, (uint32_t) drew);
                t->n.draws += (uint32_t) drew;
                i += drew;
            }
            if (e > i) { // (the renderer stopped short: i goes the full way, and the run ends)
                stop = true;
                break;
            }
        }
        if (stop) break;
    }
    one->imageXscale = xs0;
    vm->currentEventType = wasType;
    return i;
}
#endif
// (this file's T1 constants were the cameras'; the adapter's lines after it are the composer's: ctr_t1_log.h's own)
#ifdef CTR_T1_LOG_H
#undef CTR_T1_RO
#undef CTR_T1_FILE
#define CTR_T1_RO
#define CTR_T1_FILE ("T1 " __FILE_NAME__)
#endif
// Neon-X (ctr_neonx_m0b.inc), Split's renderer on the cameras: after the T1 constants are the composer's again, so its
// release-form lines carry its own file's name (tools/compose/t1_codes.py) rather than this file's.
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
#include "ctr_neonx_m0b.inc"
#endif
