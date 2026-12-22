// benchhid: a bench scene script's console button and stylus words (engine/src/bench_script.h's keys), as the console's
// own input reads see them. UNDERTALE lab builds only: platform/3ds/diag/ctr_bench_hid.c is the 3DS adapter
// (CMakeLists.txt, "benchhid"); this is its pure state machine, free of 3ds.h so a host compiler can build and test
// it without the console's headers.
//
// The script's tick says what it holds (CtrBenchHid_key). Each HID scan is one input epoch (CtrBenchHid_scan): only a
// scan changes what the reads see, so every read until the next scan sees the same held set, presses and releases
// (against the scan before), pen point and ownership, however often and whenever in the frame it is read. A press
// made by a tick shows from the next scan on, as a player's press between two scans does.
//
// Ownership: nothing changes until the script presses one of these during a running test; the next scan takes the
// reads over. From then the reads see the player's SELECT, L, R and stylus as up and the script's in their place. The
// face buttons and the D-pad (CTR_BENCH_HID_SHARED) are both sides': a read sees one held while the script or the
// player holds it, pressed when the first of them presses it and released when the last lets go, so a player's press
// always shows. Every other button (START, ZL, ZR, the Circle Pad) is the player's alone, as before; the game's own
// take stays the script's alone (below). The player's own chords are the way out: at a scan where the player
// holds START, or SELECT and L together, the reads are the player's alone, so START still cancels the test,
// SELECT+START still quits and SELECT+L still takes a screenshot, and no chord is ever half the script's and half the
// player's. When the player lets go the reads are the script's again with no new press or release from that alone: its
// buttons held throughout stay held. Ownership ends with the script that took it (CtrBenchHid_scriptEnded:
// the scene's end, a failure, a cancel) or with the test: its last scans release what it held and, if Options is still
// up from the script's own SELECT, press SELECT once more so Options closes the ordinary way (CtrBenchHid_scan's
// teardown), then the reads are the player's again. A test's next scene owns nothing until its own script presses.
// The game's take while the script owns the input is the script's alone (CtrBenchHid_takeScript: the input latch's
// rules, one sample a frame).
//
// A takeover whose press holds the pen shows the script's buttons up at its scan, and that ownership then shows the
// script one scan late throughout (CtrBenchHid.lag): each scan sees what the script held at the scan before, buttons
// and point, so every tap keeps its length, its release and its point, ticks running as ever. A teardown drops what
// is still on its way. Before the takeover the game's take is off (inputlate: a running test's input is the
// script's), so every stylus user let go of its gesture each sample, and one that first sees a menu with the pen
// already down treats it as a stroke begun unseen and waits for a lift (touchmenus, the Hotland elevator,
// touchmap2950). A player's tap always comes after such a live sample with the pen up; the takeover gives the
// script's one too.
#ifndef CTR_BENCH_HID_H
#define CTR_BENCH_HID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctr_input_latch.h"

// libctru key bits (3ds/services/hid.h), kept independent of 3ds.h like ctr_input_combo.h's.
enum {
    CTR_BENCH_HID_A = 1u << 0,
    CTR_BENCH_HID_B = 1u << 1,
    CTR_BENCH_HID_SELECT = 1u << 2,
    CTR_BENCH_HID_START = 1u << 3,
    CTR_BENCH_HID_DRIGHT = 1u << 4,
    CTR_BENCH_HID_DLEFT = 1u << 5,
    CTR_BENCH_HID_DUP = 1u << 6,
    CTR_BENCH_HID_DDOWN = 1u << 7,
    CTR_BENCH_HID_R = 1u << 8,
    CTR_BENCH_HID_L = 1u << 9,
    CTR_BENCH_HID_X = 1u << 10,
    CTR_BENCH_HID_Y = 1u << 11,
    CTR_BENCH_HID_TOUCH = 1u << 20,
};
// The script's in place of the player's while it owns the reads.
#define CTR_BENCH_HID_OWNED (CTR_BENCH_HID_SELECT | CTR_BENCH_HID_L | CTR_BENCH_HID_R | CTR_BENCH_HID_TOUCH)
// The script's and the player's together. START is in neither: a scripted START would be the player's way out (it
// cancels the test in main.c and ctr_benchmark.c, and gives the player every read back), so it stays the player's.
#define CTR_BENCH_HID_SHARED                                                                                           \
    (CTR_BENCH_HID_A | CTR_BENCH_HID_B | CTR_BENCH_HID_X | CTR_BENCH_HID_Y | CTR_BENCH_HID_DRIGHT |                    \
     CTR_BENCH_HID_DLEFT | CTR_BENCH_HID_DUP | CTR_BENCH_HID_DDOWN)
// Options opened by the script's SELECT and still up after this many scans fails the scene (BENCH_WAIT_LIMIT's 60 s),
// so an open with no close can never hold an unattended test.
#define CTR_BENCH_HID_MENU_LIMIT 1800
// The teardown's scans at most: Options closes on the first SELECT (CtrMenu_update), so past this it hands back anyway.
#define CTR_BENCH_HID_TEARDOWN_LIMIT 8

typedef struct {
    const void* owner;      // the script whose press took the input (NULL: none)
    uint32_t want;          // its buttons after its last tick
    int16_t wantX, wantY;   // and its pen point
    uint32_t held, prev;    // the buttons the reads see from the script at this scan and at the scan before
    uint32_t physical;      // the player's buttons at the last scan
    uint32_t prevPhysical;  // and at the scan before (the shared buttons' edges)
    uint32_t lagWant;       // with lag: the script's buttons at the last scan, the reads' at this one
    int16_t lagX, lagY;     // and its pen point
    int16_t x, y;           // the pen point at this scan
    uint16_t menuScans;     // scans Options has been up since the script's SELECT opened it
    uint8_t teardown;       // scans since the owner went
    bool arming;            // the owner pressed since the last scan: the next scan takes the reads over
    bool armed;             // the reads are taken over (only a scan sets or clears it)
    bool ending;            // the owner is gone: release, close Options if it opened it, then hand back
    bool human;             // the player holds START, or SELECT and L, at this scan: the reads are the player's alone
    bool menuOpen;          // Options was up at main's last admission check
    bool menuByScript;      // and the script's SELECT opened it
    bool latchLive;         // the script's take latch below is in use
    bool lag;               // the takeover's press held the pen: the reads show the script one scan late (above)
    CtrInputLatch latch;
} CtrBenchHid;

static inline bool CtrBenchHid_owns(const CtrBenchHid* s) {
    return s->armed && !s->human;
}

// The script's tick: a button (owned or shared) goes down or up; a pen press with its point (bottom screen pixels).
// False, with nothing changed, outside a running test, for a bad button or point, or from a second script while one
// owns the input.
static inline bool CtrBenchHid_key(CtrBenchHid* s, const void* script, uint32_t button, int32_t x, int32_t y, bool down,
                                   bool running) {
    if (!running || button == 0 || (button & (button - 1)) != 0 ||
        (button & ~(uint32_t) (CTR_BENCH_HID_OWNED | CTR_BENCH_HID_SHARED)) != 0)
        return false;
    if (s->owner != NULL && s->owner != script) return false;
    if (!down) {
        s->want &= ~button;
        return true;
    }
    if (button == CTR_BENCH_HID_TOUCH) {
        if (x < 0 || x >= 320 || y < 0 || y >= 240) return false;
        s->wantX = (int16_t) x;
        s->wantY = (int16_t) y;
    }
    s->owner = script;
    s->want |= button;
    s->ending = false;
    s->teardown = 0;
    if (!s->armed) s->arming = true;
    return true;
}

// The script is gone (freed). Its input is let go from the next scan; ownership ends after the teardown.
static inline void CtrBenchHid_ended(CtrBenchHid* s, const void* script) {
    if (script == NULL || s->owner != script) return;
    s->owner = NULL;
    s->want = 0;
    s->arming = false;
    if (s->armed) s->ending = true;
}

// A HID scan (the input epoch), with the player's buttons it read.
static inline void CtrBenchHid_scan(CtrBenchHid* s, uint32_t physicalHeld, bool running) {
    uint32_t lastPhysical = s->physical;
    s->prevPhysical = lastPhysical;
    s->physical = physicalHeld;
    bool closing = s->armed && s->menuByScript && s->menuOpen;
    if (!running && !closing) {
        // No test, and nothing of the script's left up: the player's input, nothing held, nothing kept.
        if (s->armed || s->arming || s->owner != NULL) *s = (CtrBenchHid) {.physical = physicalHeld};
        return;
    }
    if (!running) {
        s->owner = NULL;
        s->want = 0;
        s->arming = false;
        s->ending = true;
    }
    if (s->arming) {
        // The takeover is a change of the reads like any other: the player's SELECT, L, R and pen held at the last
        // scan go up, the script's go down (a button both hold stays held); with the pen, one scan late (above).
        s->arming = false;
        s->armed = true;
        s->held = lastPhysical & CTR_BENCH_HID_OWNED;
        s->lag = (s->want & CTR_BENCH_HID_TOUCH) != 0;
        s->lagWant = 0;
    }
    if (!s->armed) return;
    s->prev = s->held;
    s->human = (physicalHeld & CTR_BENCH_HID_START) != 0 ||
               (physicalHeld & (CTR_BENCH_HID_SELECT | CTR_BENCH_HID_L)) == (CTR_BENCH_HID_SELECT | CTR_BENCH_HID_L);
    if (!s->ending) {
        // Held on through the player's chord, unseen: its end shows only what the script itself changed meanwhile.
        if (s->lag) {
            s->held = s->lagWant;
            s->x = s->lagX;
            s->y = s->lagY;
            s->lagWant = s->want;
            s->lagX = s->wantX;
            s->lagY = s->wantY;
        } else {
            s->held = s->want;
            s->x = s->wantX;
            s->y = s->wantY;
        }
    } else {
        // Teardown: everything released first, nothing still on its way delivered; Options the script opened gets one
        // more SELECT press, the close it would have made; once nothing is held and Options is down, the reads are the
        // player's again.
        s->lag = false;
        s->held = !s->human && closing && (s->prev & CTR_BENCH_HID_SELECT) == 0 ? CTR_BENCH_HID_SELECT : 0;
        if ((s->held == 0 && s->prev == 0 && !closing) || ++s->teardown > CTR_BENCH_HID_TEARDOWN_LIMIT) {
            *s = (CtrBenchHid) {.physical = physicalHeld};
            return;
        }
    }
    if (closing && !s->ending && s->menuScans < UINT16_MAX) s->menuScans++;
}

// The reads (hidKeysHeld, hidKeysDown, hidKeysUp) of this epoch, from the player's. During the player's chord (human)
// they are the player's buttons, but never their pen: the stylus is read only by the game (the Trackpad, the quiz), so
// it stays the script's, held back like the script's buttons. A shared button's edges are the union's: the script's and
// the player's held at this scan against both at the scan before.
static inline uint32_t CtrBenchHid_held(const CtrBenchHid* s, uint32_t physical) {
    if (s->armed && s->human) return physical & ~(uint32_t) CTR_BENCH_HID_TOUCH;
    return CtrBenchHid_owns(s) ? (physical & ~(uint32_t) CTR_BENCH_HID_OWNED) | s->held : physical;
}
static inline uint32_t CtrBenchHid_down(const CtrBenchHid* s, uint32_t physical) {
    if (s->armed && s->human) return physical & ~(uint32_t) CTR_BENCH_HID_TOUCH;
    if (!CtrBenchHid_owns(s)) return physical;
    uint32_t now = s->physical | s->held, before = s->prevPhysical | s->prev;
    return (physical & ~(uint32_t) (CTR_BENCH_HID_OWNED | CTR_BENCH_HID_SHARED)) |
           (s->held & ~s->prev & CTR_BENCH_HID_OWNED) | (now & ~before & CTR_BENCH_HID_SHARED);
}
static inline uint32_t CtrBenchHid_up(const CtrBenchHid* s, uint32_t physical) {
    if (s->armed && s->human) return physical & ~(uint32_t) CTR_BENCH_HID_TOUCH;
    if (!CtrBenchHid_owns(s)) return physical;
    uint32_t now = s->physical | s->held, before = s->prevPhysical | s->prev;
    return (physical & ~(uint32_t) (CTR_BENCH_HID_OWNED | CTR_BENCH_HID_SHARED)) |
           (s->prev & ~s->held & CTR_BENCH_HID_OWNED) | (before & ~now & CTR_BENCH_HID_SHARED);
}
// A lab probe's own presses for hidKeysDown (menusound's, diag/ctr_audio_capture.c): none while a scene script holds
// the reads (armed: its scans, the player's chord and the teardown alike). There a probe SELECT would pass for the
// script's (CtrBenchHid_admit), its START would cancel the scene and its SELECT would retrigger a held SELECT+L. Each
// read that drops some counts in *refused.
static inline uint32_t CtrBenchHid_probe(const CtrBenchHid* s, uint32_t keys, uint32_t* refused) {
    if (keys == 0 || !s->armed) return keys;
    (*refused)++;
    return 0;
}
// hidTouchRead: true with the script's point (0, 0 with its pen up, as the panel reports; pen up during the player's
// chord), false: read the panel.
static inline bool CtrBenchHid_touch(const CtrBenchHid* s, int16_t* x, int16_t* y) {
    if (!s->armed) return false;
    bool pen = !s->human && (s->held & CTR_BENCH_HID_TOUCH) != 0;
    *x = pen ? s->x : 0;
    *y = pen ? s->y : 0;
    return true;
}

// The game's take while the script owns it: the script's buttons and pen alone, never the player's.
static inline void CtrBenchHid_game(const CtrBenchHid* s, uint32_t* held, uint32_t* down) {
    *held = s->held;
    *down = s->held & ~s->prev;
}

// main.c's Options admission, every frame (CtrBenchHid_mainCombo, its lab-only call): whether Options was up, and
// whether the script's own SELECT may open it now although a test is running. combo is the combo's verdict on this
// frame's reads (ctr_input_combo.h: SELECT pressed alone, the player's buttons included, directions aside; optmenu's
// hold-back for L and R): while the script owns the reads, their SELECT is the script's. Not with the picker up or a
// teardown under way.
static inline bool CtrBenchHid_admit(CtrBenchHid* s, bool open, bool combo, bool picker) {
    s->menuOpen = open;
    if (!open) {
        s->menuByScript = false;
        s->menuScans = 0;
    }
    bool admit = !open && combo && !picker && CtrBenchHid_owns(s) && !s->ending;
    if (admit) s->menuByScript = true;
    return admit;
}

// The script's tick asks whether it may go on: not when Options its SELECT opened has been up past the limit.
static inline bool CtrBenchHid_alive(const CtrBenchHid* s, const void* script) {
    return s->owner != script || s->menuScans <= CTR_BENCH_HID_MENU_LIMIT;
}

// The script's game input, through the input latch's own rules (mapping, L's chord guard and tap, the release-to-arm
// after a menu or a notice), sampled once a frame. held and down are CtrBenchHid_game's (after any remap of the
// stylus code above it); enabled and suppressHeld are inputlate's.
static inline CtrInputEdges CtrBenchHid_takeScript(CtrBenchHid* s, const CtrInputMap* map, uint32_t held, uint32_t down,
                                                  bool enabled, bool suppressHeld) {
    if (!s->latchLive) {
        // Its first take: nothing of the script's was held before the takeover, so a press is a press, unless the
        // take is off now (a menu or a notice up): its enabling then rebases, as the player's does.
        s->latch = (CtrInputLatch) {.map = *map, .enabled = enabled};
        s->latchLive = true;
    }
    CtrInputLatch_sample(&s->latch, held);
    if (suppressHeld) CtrInputLatch_rebase(&s->latch, map, held);
    return CtrInputLatch_frame(&s->latch, map, held, down, enabled, 0);
}

// A take while the script doesn't own the input (the player's instead). Once ownership has ended the next takeover
// starts afresh; while the player's START holds it back, the script's keys still held when it comes back wait for
// their release, as the player's own do after a menu.
static inline void CtrBenchHid_takeOff(CtrBenchHid* s) {
    if (!s->armed) s->latchLive = false;
    else s->latch.enabled = false;
}

// ===[ One game keyboard, two script sources ]===
// The script's VK keys (keys Z: bench_script.c's setKey) and the game keys its buttons send (inputlate's delivery) reach
// the same keyboard. Each source's hold is kept; a key is down while either holds it: a press of a key the other
// source holds makes no second press, a release while the other still holds it lifts nothing, and the last release
// lifts it. Either order, any teardown. CtrBenchHid_keyDown / _keyUp: whether to pass the call on to the keyboard.
enum { CTR_BENCH_HID_VK, CTR_BENCH_HID_PAD };
typedef struct {
    const void* keyboard;
    uint32_t hold[2][8]; // [source][key / 32]: 256 key codes
} CtrBenchHidKeys;

static inline bool CtrBenchHid_keyEdge(CtrBenchHidKeys* k, const void* keyboard, int source, int32_t key, bool down) {
    if (key < 0 || key >= 256) return true;
    if (k->keyboard != keyboard) *k = (CtrBenchHidKeys) {.keyboard = keyboard};
    uint32_t bit = 1u << (key & 31);
    uint32_t* mine = &k->hold[source][key >> 5];
    bool other = (k->hold[!source][key >> 5] & bit) != 0;
    if (down) *mine |= bit;
    else *mine &= ~bit;
    return !other;
}

#endif
