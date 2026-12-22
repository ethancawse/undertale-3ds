// The split battle layout (battlesplit): the enemy and its grid on the top screen; the box, SOUL, attacks,
// text, HUD and buttons on the bottom.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "ctr_display.h"

// settings.ini battle_layout (and --ini battle_layout=N): 0 Original, 1 Split A, 2 Split C (--ini only; settings.ini's 2
// loads as 1: z_benchsettings.c's bsLegacyLayout), 3 Top screen (the whole battle on the top screen, with the game moved
// up for it when below; ctr_layout.h's CTR_LAYOUT_BATTLE_TOP). Top screen is not offered on the 3DS Options page,
// so 3 is refused like any value out of range: a release build loads Original, a dev build its
// default (Split; dev builds are lab-only). Its code paths stay, unreached.
enum { CTR_BATTLE_LAYOUT_ORIGINAL = 0, CTR_BATTLE_LAYOUT_A = 1, CTR_BATTLE_LAYOUT_C = 2, CTR_BATTLE_LAYOUT_TOP = 3,
       CTR_BATTLE_LAYOUT_COUNT = 3 };

// Where the two layers land, in screen pixels.
typedef struct {
    int16_t bandRows; // the top shows application surface rows 0..bandRows-1 (native rows, 0.5 per room pixel)
    int16_t topDy;    // ... from top screen row topDy, centred across as today
    int16_t bottomDy; // the arena layer's row 0 is at bottom screen row bottomDy (column 0 at column 0)
} CtrLayoutPlace;

// The one layout function: a preset and the encounter's band height (native rows) to the places. False for
// Original or an unknown preset.
bool CtrLayout_place(int32_t layout, int32_t bandRows, CtrLayoutPlace* out);

// What the screens do, from the stored settings. Today each value is the setting as stored; a later "3DS mode"
// setting changes only this function.
typedef struct {
    bool dialogueBottom;
    int32_t battleLayout;
} CtrLayoutPolicy;
void CtrLayout_policy(const CtrDisplaySettings* settings, CtrLayoutPolicy* out);

// The battle_layout in effect: the options menu's change, else --ini's, else settings.ini's.
int32_t CtrBattlesplit_setting(void);
// The options menu's change: in effect from the next frame (an admitted battle splits or stops), and written to
// settings.ini when the menu saves. Out-of-range values are ignored.
void CtrBattlesplit_setSetting(int32_t value);

// The renderer's side (ctr_renderer.c's end), for z_battlesplit.c.
struct Renderer;
struct Runner;
#if defined(__3DS__) && defined(ENABLE_WAD16)
bool CtrBattlesplit_originalPageDraw(const struct Renderer* renderer);
#if defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
// Replays temporarily install the inner table but are still composed draws.
extern const struct Renderer* ctrBsReplayDraw;
#endif
#endif
bool CtrRenderer_bsAllowed(struct Renderer* renderer);
int32_t CtrRenderer_bsPrepare(struct Renderer* renderer, bool on);
bool CtrRenderer_bsBegun(struct Renderer* renderer);
void CtrRenderer_bsClearLayer(struct Renderer* renderer);
void CtrRenderer_bsLayer(struct Renderer* renderer, int32_t layer);
bool CtrRenderer_bsAppBound(struct Renderer* renderer);
// With this band, submit only the full native secondary layer at zero offset.
// The stock top presentation still owns the main application view.
enum { CTR_RENDER_LAYER_BOTTOM_ONLY = -1 };
void CtrRenderer_bsPresent(struct Renderer* renderer, int32_t band, int32_t topDy, int32_t bottomDy);
void CtrRenderer_originalTwinViews(struct Runner* runner, int32_t gameW, int32_t gameH, bool debugShowCollisionMasks,
                                   void (*drawViews)(struct Runner*, int32_t, int32_t, bool));
uint32_t CtrRenderer_bsMoveGame(struct Renderer* renderer, bool below, uint32_t saved);
// Placement (c), the split default (appended blocks of both files): CtrRenderer_bsPresent with the bottom in two
// pieces when CtrBattlesplit_seam() names a seam row (0: one piece, (b)). CtrLayout_bottomSeam: true when the bottom
// is two pieces this frame; screen rows from *seamY down show the layer unlifted, rows above *seamY - *lift show it
// lifted as CtrLayout_bottomView says, and the rows between are black (design section 20).
int32_t CtrBattlesplit_seam(void);

// Draw arguments for the part of Mad Dummy's descending ghost above the source view.
typedef struct {
    int32_t tpagIndex;
    float x, y, originX, originY, alpha;
    uint32_t color;
} CtrBsGhostMargin;
void CtrRenderer_bsGhostMargin(struct Renderer* renderer, const CtrBsGhostMargin* ghost, int32_t topDy);

bool CtrLayout_bottomSeam(int32_t* seamY, int32_t* lift);
// The Split's flash (z_battlesplit.c's end): a split frame's cover draws that went on both
// layers, their colour (0xBBGGRR) and alpha as the game drew them, in draw order. Nothing presents them any more
// (bsflash and bsgap are gone with the legacy Split route); the notes stay in the tall state's layout.
#define CTR_BS_FLASH_MAX 4
typedef struct {
    uint32_t color[CTR_BS_FLASH_MAX];
    float alpha[CTR_BS_FLASH_MAX];
    // Each draw's place in the renderer's ring (CtrRenderer_bsFlashMark before and after it): from and gen[0] before, to
    // and gen[1] after (gen: vertexCount - vertexUsed, which changes only when the ring starts over). gen[0] != gen[1]:
    // the ring started over during the draw, its vertices from from to the old part's end and from 0 to to.
    uint32_t from[CTR_BS_FLASH_MAX], to[CTR_BS_FLASH_MAX], gen[CTR_BS_FLASH_MAX][2];
    uint32_t n;
} CtrBsFlash;
// The hinge rows (z_battlesplit.c's end, UNDERTALE only): the rows of the screens' pitch between
// the top screen's last row and the bottom screen's first on this console: settings.ini's hinge_rows (0 to 160) as read
// at boot, else the model's (from the hinge table; 0 for a model it does not know).
int CtrBattlesplit_hingeRows(void);
// The composer on the Split route (diag/ctr_m0b.inc, a CTRPORT_M0B build only): z_battlesplit.c's hooks. Without
// the word each is empty and the file compiles as before.
#ifdef CTRPORT_M0B
struct Runner;
void CtrM0b_views(void* split, struct Runner* runner);
void CtrM0b_done(void);
void CtrM0b_leave(void);
bool CtrM0b_ini(const char* line);
void CtrM0b_file(const char* line);
bool CtrM0b_runOff(void);
bool CtrM0b_batchOff(void);
int32_t CtrM0b_runAt(struct Renderer* renderer, float x, float y, float angleDeg, int32_t turned);
void CtrM0b_gather(int32_t n);
// The runner's batch (ctr_m0b_fast.inc): the count drawn there, or -1 for the wrapper's own way.
int32_t CtrM0b_batch(struct Renderer* renderer, const float* xy, int32_t n);
// A battle frame this tree does not split, drawn from the pieces by backend 2 (compose_m0b = 9 with
// compose_m0b_backend = 2), or counted by its census (compose_m0b = 1 with it): ctr_m0b.inc, "Unsplit frames on the
// draw path". The draw path's own entries make its targets and present them (ctr_drawpath.inc), and
// are weak here so a build without the draw path links.
void CtrM0b_frameStart(struct Renderer* renderer);
void CtrM0b_frameBegun(struct Renderer* renderer);
void CtrM0b_left(void);
void CtrM0b_present(struct Renderer* renderer);
bool CtrDrawpath_frameStart(struct Renderer* renderer, bool on) __attribute__((weak));
bool CtrDrawpath_frameBegun(struct Renderer* renderer) __attribute__((weak));
bool CtrDrawpath_present(struct Renderer* renderer) __attribute__((weak));
bool CtrDrawpath_guardPrepare(struct Renderer* renderer, bool eligible, bool legacy) __attribute__((weak));
bool CtrDrawpath_guardClaim(struct Renderer* renderer) __attribute__((weak));
bool CtrDrawpath_guardPresent(struct Renderer* renderer, bool touchWhole) __attribute__((weak));
void CtrDrawpath_guardOrdinary(struct Renderer* renderer) __attribute__((weak));
bool CtrM0b_guardOwnsBottom(void);
#define BS_M0B_START(renderer) CtrM0b_frameStart(renderer)
#define BS_M0B_BEGUN(renderer) CtrM0b_frameBegun(renderer)
#define BS_M0B_LEFT() CtrM0b_left()
#define BS_M0B_PRESENT(renderer) (CtrM0b_present(renderer), CtrM0b_touchPresent(renderer))
#define BS_M0B_LEAVE() CtrM0b_leave()
#define BS_M0B_INI(line) CtrM0b_ini(line) ? true :
#define BS_M0B_RUN(leaves) (CtrM0b_runOff() || (leaves))
#define BS_M0B_RUN_AT(renderer, x, y, angle, turned) do { int32_t k_ = CtrM0b_runAt((renderer), (x), (y), (angle), (turned)); if (k_ != 0) return k_ == 2; } while (0)
#define BS_M0B_BATCH(stays) (!CtrM0b_batchOff() && (stays))
#define BS_M0B_BATCH0(batch) (CtrM0b_batchOff() ? 0 : (batch))
#define BS_M0B_GATHER(renderer, xy, n) do { int32_t k_ = CtrM0b_batch((renderer), (xy), (n)); if (k_ >= 0) return k_; } while (0)
#define BS_M0B_FILE(probe, line) do { if ((probe) != nullptr) CtrM0b_file(line); } while (0)
// The stylus on a composed frame (diag/ctr_m0b.inc, "Touch on the shown frame"): while the frame on the screens is one
// the draw path presented whole from the composer's pieces, CtrLayout_bottomView's corner and CtrLayout_bottomSeam's
// pieces come from that frame's touch maps. CtrM0b_touchSeam: -1 when no composed frame is shown, else the answer (0
// one piece, 1 two). CtrM0b_touchPresent publishes the maps after the present's verdict.
bool CtrM0b_touchShown(void);
// Actual composed Bottom content, independent of the presence of a touch map.
bool CtrM0b_fpsBottomShown(void);
bool CtrM0b_touchView(float perPx, float* roomX0, float* roomY0);
int32_t CtrM0b_touchSeam(int32_t* seamY, int32_t* lift);
void CtrM0b_touchPresent(struct Renderer* renderer);
#define BS_M0B_TOUCH_VIEW(out) CtrM0b_touchView((out)->roomPerPx, &(out)->roomX0, &(out)->roomY0)
#define BS_M0B_TOUCH_SEAM(seamY, lift) do { int32_t k_ = CtrM0b_touchSeam((seamY), (lift)); if (k_ >= 0) return k_ != 0; } while (0)
#else
#define BS_M0B_LEAVE() ((void) 0)
#define BS_M0B_INI(line)
#define BS_M0B_RUN(leaves) (leaves)
#define BS_M0B_RUN_AT(renderer, x, y, angle, turned) ((void) 0)
#define BS_M0B_BATCH(stays) (stays)
#define BS_M0B_BATCH0(batch) (batch)
#define BS_M0B_GATHER(renderer, xy, n) ((void) 0)
#define BS_M0B_FILE(probe, line) ((void) 0)
#define BS_M0B_START(renderer) ((void) 0)
#define BS_M0B_BEGUN(renderer) ((void) 0)
#define BS_M0B_LEFT() ((void) 0)
#define BS_M0B_PRESENT(renderer) ((void) 0)
#define BS_M0B_TOUCH_VIEW(out) false
#define BS_M0B_TOUCH_SEAM(seamY, lift) ((void) 0)
#endif
// The draw path (ctr_drawpath.inc, a CTRPORT_DRAWPATH build only): a frame its backend drew whole is
// presented by it, each panel's target on its screen unmoved (CtrM0b_present); any other frame as Original.
#ifdef CTRPORT_DRAWPATH
// Its own test keys, beside the composer's (an --ini line; settings.ini's line).
bool CtrDrawpath_ini(const char* line);
#undef BS_M0B_INI
#define BS_M0B_INI(line) CtrM0b_ini(line) ? true : CtrDrawpath_ini(line) ? true :
#undef BS_M0B_FILE
#define BS_M0B_FILE(probe, line) do { if ((probe) != nullptr) { CtrM0b_file(line); (void) CtrDrawpath_ini(line); } } while (0)
#endif
// presentpub (CTRPORT_PRESENTPUB, every drawpath build; ctr_presentpub.h, ctr_gpu_queue.c): its lab
// key presentpub = 0 (an --ini line; settings.ini's line) keeps the stock single page in the same package, the A arm of
// an A/B. Which frames are the composed route's is the draw path's verdict (ctr_drawpath.inc's CtrDrawpath_present),
// bound to its GX generation at C3D_FrameEnd: no hook in the Split chain. Without the draw path, nothing.
#ifdef CTRPORT_PRESENTPUB
bool CtrGpu_presentpubIni(const char* line);
#undef BS_M0B_INI
#define BS_M0B_INI(line) CtrM0b_ini(line) ? true : CtrDrawpath_ini(line) ? true : CtrGpu_presentpubIni(line) ? true :
#undef BS_M0B_FILE
#define BS_M0B_FILE(probe, line) do { if ((probe) != nullptr) { CtrM0b_file(line); (void) CtrDrawpath_ini(line); (void) CtrGpu_presentpubIni(line); } } while (0)
#endif
// The release form (CTRPORT_M0B_T1, z_battlesplit.c with a release URL): a settings.ini line and an --ini line go to
// the adapter alone, whose allow-list takes a release's keys and ignores, and says once, every other key of the
// composer's, the draw path's included (diag/ctr_m0b.inc, "Lab keys in a release").
#ifdef CTRPORT_M0B_T1
#undef BS_M0B_INI
#define BS_M0B_INI(line) CtrM0b_ini(line) ? true :
#undef BS_M0B_FILE
void CtrM0b_fileLine(const char* line, size_t size); // (the buffer's size: a line longer than it is never read)
#define BS_M0B_FILE(probe, line) do { _Static_assert(sizeof (line) > sizeof (char*), "bsReadFile's buffer"); \
    if ((probe) != nullptr) CtrM0b_fileLine(line, sizeof (line)); } while (0)
void CtrM0b_fileBegin(void); // bsReadFile's open of the file: its first chunk starts a line, whatever the last read left
#define BS_M0B_FILE_BEGIN() CtrM0b_fileBegin()
#endif
#ifndef BS_M0B_FILE_BEGIN
#define BS_M0B_FILE_BEGIN() ((void) 0) // (only a release's settings reader needs bsReadFile's open)
#endif
