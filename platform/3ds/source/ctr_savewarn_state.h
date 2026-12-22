#ifndef CTR_SAVEWARN_STATE_H
#define CTR_SAVEWARN_STATE_H

#include <stdint.h>

// Who had the bottom screen in a frame, and why a Split frame's panel went to no screen.
// A signed cause puts the expected values below the unexpected values.
enum { SW_GAMEOVER = -1, SW_NONE = 0, SW_BENCH = 1, SW_MENU = 2, SW_SAVE = 3, SW_TARGET = 4 };

typedef struct {
    uint32_t failures;   // given-up writes (CtrSafeSave_failed calls), any thread
    uint32_t seen;       // failures already handled (shown, or with the consoles on the bottom screen)
    uint32_t expected;   // Split targets absent for the test or the game-over handoff
    uint32_t unexpected; // and UNEXPECTED
    void* renderer;      // the game's (main's yield's argument)
    int32_t frame;       // the game's frame at the last yield
    int32_t runFrom;     // the current run of frames to no screen: its first frame and its last
    int32_t runTo;
    int32_t holdFrames;  // frames the warning has been up with the menu shut, since its last failure
    int32_t testAt[2];   // savefail test builds: frames to raise a failed save at (0 none, -1 raised)
    int16_t ackAfter;    // savefail test builds: frames before an injected warning goes on by itself (0 = as any run)
    uint8_t hold;        // the warning is up (or waits behind the options menu): the failed saves it is for (to 255)
    uint8_t lastBorrow;  // who had the bottom screen last frame (SW_*)
    uint8_t pendLost : 1; // last frame's Split panel went to no screen (counted once it is known the frame was shown)
    uint8_t paused : 1;   // this frame is paused here, not for the options menu (fpshonest's FPS window reads it)
    uint8_t lastYield : 1; // the yield given last frame
    uint8_t menuWas : 1;  // the options menu was open at the last yield
    uint8_t boxBefore : 1; // text shown below as the bottom screen was last lent (the game's, before the menu or test)
    uint8_t heldNow : 1;  // this frame is paused here: the key edges its input made are dropped at the yield
    uint8_t litBottom : 1; // the modal borrowed Bottom's backlight
    uint8_t testHold : 1; // savefail test builds: this hold is injected, not a failed write
    uint8_t pendCause;   // encoded as a byte for the renderer's borrower check
    int8_t runCause;     // the current run's cause (SW_NONE: no run)
    uint8_t unattended;  // 1 attended, 2 unattended (asked at each failure the warning takes); 0 before the first
    uint8_t options : 4; // the options page (once a run): 0 not shown yet, 1 up, 2 shown
    uint8_t placed : 4;  // the page could not be drawn: 2 (to log), 3 logged. Cleared as the warning goes.
    uint8_t drawn;       // what is drawn: the shown buffer's address bits, A's line (bit 1) and bit 0; 0 nothing yet
    uint8_t presents;    // the renderer's shown frames (low byte) at the yield that set pendLost
    uint8_t testPending; // savefail test builds: raised warnings still waiting for the screen (at most two)
} SwState;

#endif
