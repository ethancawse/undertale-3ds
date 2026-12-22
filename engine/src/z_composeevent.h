// A draw's site: the call in the running event's own code that leads to the draw (compose/compose.h, "Which call of
// an event drew"). For the two readers of a site: the composer's adapter on the console (CTRPORT_M0B:
// platform/3ds/diag/ctr_m0b.inc) and the host recorder (ENABLE_M0REC). Both read it through the same function here,
// so a site they disagree on can only be numbered differently by the builder.
//
// The site is read from what the VM keeps anyway, and vm.c carries nothing for it:
//   ctx->currentCodeIndex   the code entry whose code runs: an event's, or a script's the event called. Set where
//                           code is entered (vm.c: runCodeEntry, VM_runEventBound, runScriptFrameWith) and put back
//                           where it returns (runScriptFrameWith, VM_endEventRun, the runner's executeCode).
//   ctx->callStack          a CallFrame for each script call under way, the newest first, with the caller's entry,
//                           instruction position and bytecode in it (runScriptFrameWith: the one place a frame is
//                           pushed, and the one place it is popped).
// A reader (ComposeEventReader) adds the one thing the VM does not say: a bit for each code entry that is an
// object's event (every action of every event in OBJT). An event's code is entered with no frame of its own and
// runs on the call stack as it found it; everything it calls that is the game's code is entered with a frame. So
// the event whose code runs is the VM's entry when that is an event's, and else the caller in the first frame, from
// the top, whose caller is an event's.
//
// ComposeEvent_site(reader, ctx, &site): the site of the draw under way; false for a draw with none.
//   - The VM's entry is an event's: the call under way is the event's own, and the VM's ip is the address after
//     it. The interpreter and generated code both set it before they make a call (a call is 8 bytes).
//   - Else the frames are walked from the top to the first whose caller is an event's entry: that frame was pushed
//     by the event's own call, and its saved ip is that address, however deep the scripts have nested since. A
//     function that is a script in one build and native code in another gives the same site in both: native code
//     pushes no frame and the entry and ip stay the event's.
//   - An event run from inside another's script (a create from instance_create, event_user, event_inherited, ...)
//     is the VM's entry while it runs, and the walk never reaches the outer one. When it returns the runner puts
//     the outer entry and ip back.
//   - No event's entry on the way down: no site. That is every draw made outside an event's code. The VM does not
//     clear its entry when an event returns; outside every event it names the last code that was run with nothing
//     put back after it, which is a room's creation code or a start-up script and never an object's event, with
//     no frame under it. So the default draw of an instance, and every draw the engine makes itself, has no site.
// The address is the VM's ip, an offset from the start of the entry's bytecode (the builder numbers a call only in an
// entry whose bytecode starts at 0).
//
// What the rule rests on, pinned in tools/compose/test_m0b_site.py:
//   - the places that set the VM's entry and push or pop a frame are the ones named above and no others;
//   - every way an event's code is entered puts back the entry it found (the runner's executeCode, VM_endEventRun),
//     and the runs of code that put nothing back (a room's creation code, the start-up scripts) are no event's;
//   - no draw is made between two events of one event run (VM_beginEventRun .. VM_endEventRun), where the entry
//     still names the event before: the runner's only such loop (Runner_executeEventForAll's) runs events and
//     nothing else, and an instance's Draw event is run one at a time (drawInstanceNormally);
//   - code that is entered with no frame and is no object's event (a room's and its instances' creation code, a
//     timeline's moments) is run by the runner between events, never from inside an event's code. Run from inside
//     one, with a script's frame on the stack, a draw in it would read as the outer event's call.
//
// COMPOSE_EVENT_DUAL (a test build: CTRPORT_M0B_DUAL): the rule's check. vm.c then also keeps a marker of its own,
// set and put back around the run of an event's code in the two bodies every event's code goes through
// (COMPOSE_EVENTCODE_BEGIN / END in runCodeEntry and VM_runEventBound: 184 bytes in the VM's three hottest
// functions, which is why no other build has it), and ComposeEvent_siteByMarker reads the site from it:
//   ComposeEvent_code   the code entry of the event whose code runs; -1 while none runs
//   ComposeEvent_base   the VM's call stack as that event's code began
//   ComposeEvent_runs   the runs of an event's code so far
// A reader of such a build asks both and counts the draws they differ on. Without the flag the three macros are
// nothing and vm.c is as it is in a build with no reader.
//
// ComposeEvent_siteIsCall(&site): a guard, not a proof. A body that keeps no ip (an event bound to native code
// written for its entry; such bindings are made while the game runs, so no list of them can be checked up front)
// leaves an address that is no call's, most often 0. The guard says whether the instruction before it, in the event's
// own bytecode, is a call: the address inside the entry and on a word, the bytes there (the VM holds an entry's
// bytecode from before its code runs: both bodies above are given it, and generated code reads its calls' operands
// from it), and the opcode. A stale address that happens to follow another call passes: the reader that needs more
// has the builder list the calls.
//
// VM_aotIsFront(ctx, code) (vm.c): whether the function bound to a code entry now is such native code (a
// front, or a native body the builder bound through the table) and not the entry's generated function. That is exact at the time of the draw, whatever was bound since the
// game started, and it is what closes the stale address for those bodies: a reader asks it for the site's entry and
// takes no address from an entry that is a front's.
// Tested on the host with vm.c's own text of the bodies and of VM_aotIsFront: tools/compose/test_m0b_site.py.
#ifndef Z_COMPOSEEVENT_H
#define Z_COMPOSEEVENT_H

#if defined(CTRPORT_M0B) || defined(ENABLE_M0REC)
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "binary_utils.h"
#include "data_win.h"
#include "utils.h"
#include "vm.h"

bool VM_aotIsFront(const VMContext* ctx, int32_t codeIndex);

typedef struct {
    int32_t code;            // the event's code entry; -1 with no site
    uint32_t at;             // the address after the call, in that entry's bytecode
    uint32_t depth;          // the script frames pushed since the event's code began (the walk is that long)
    uint32_t end;            // the length of the entry's bytecode
    const uint8_t* bytecode; // the entry's bytecode as the VM holds it
} ComposeEventSite;

typedef struct {
    uint8_t* events; // a bit for each code entry: the entry is an object's event; nullptr until the reader is opened
    uint32_t codes;  // the code entries the bits cover
} ComposeEventReader;

static inline __attribute__((always_inline)) void ComposeEvent_index(ComposeEventReader* reader, const DataWin* dataWin);


// The reader's bits, from the game's objects. Once for a game; a second call changes nothing.
static inline void ComposeEvent_open(ComposeEventReader* reader, const DataWin* dataWin) {
    if (reader->events != nullptr) return;
    reader->codes = dataWin->code.count;
    reader->events = (uint8_t*) safeCalloc((size_t) reader->codes / 8u + 1u, 1);
    ComposeEvent_index(reader, dataWin);
}

static inline __attribute__((always_inline)) void ComposeEvent_index(ComposeEventReader* reader, const DataWin* dataWin) {
    for (uint32_t i = 0; dataWin->objt.count > i; i++) {
        const GameObject* object = &dataWin->objt.objects[i];
        for (uint32_t type = 0; OBJT_EVENT_TYPE_COUNT > type; type++) {
            const ObjectEventList* list = &object->eventLists[type];
            for (uint32_t e = 0; list->eventCount > e; e++) {
                const ObjectEvent* event = &list->events[e];
                for (uint32_t a = 0; event->actionCount > a; a++) {
                    int32_t code = event->actions[a].codeId;
                    if (code >= 0 && reader->codes > (uint32_t) code) reader->events[(uint32_t) code >> 3] |= (uint8_t) (1u << (code & 7));
                }
            }
        }
    }
}

static inline void ComposeEvent_close(ComposeEventReader* reader) {
    free(reader->events);
    reader->events = nullptr;
    reader->codes = 0;
}

static inline bool ComposeEvent_isEvent(const ComposeEventReader* reader, int32_t code) {
    return reader->codes > (uint32_t) code && (reader->events[(uint32_t) code >> 3] >> (code & 7) & 1u) != 0;
}

static inline bool ComposeEvent_site(const ComposeEventReader* reader, const VMContext* ctx, ComposeEventSite* site) {
    const CallFrame* frame = ctx->callStack;
    int32_t code = ctx->currentCodeIndex;
    uint32_t at = ctx->ip, end = ctx->codeEnd, n = 0;
    const uint8_t* bytecode = ctx->bytecodeBase;
    site->code = -1;
    site->at = site->depth = site->end = 0;
    site->bytecode = nullptr;
    if (reader->events == nullptr) return false;
    while (!ComposeEvent_isEvent(reader, code)) {
        if (frame == nullptr) return false;
        code = frame->savedCurrentCodeIndex;
        at = frame->savedIP;
        end = frame->savedCodeEnd;
        bytecode = frame->savedBytecodeBase;
        frame = frame->parent;
        n++;
    }
    site->code = code;
    site->at = at;
    site->depth = n;
    site->end = end;
    site->bytecode = bytecode;
    return true;
}

static inline bool ComposeEvent_siteIsCall(const ComposeEventSite* site) {
    if (0 > site->code || site->bytecode == nullptr || 8u > site->at || site->at > site->end || (site->at & 3u) != 0) return false;
    return BinaryUtils_readUint32Aligned(site->bytecode + site->at - 8u) >> 24 == OP_CALL;
}
#endif

#if (defined(CTRPORT_M0B) || defined(ENABLE_M0REC)) && defined(COMPOSE_EVENT_DUAL)
extern const void* ComposeEvent_base;
extern int32_t ComposeEvent_code;
extern uint32_t ComposeEvent_runs;
#define COMPOSE_EVENTCODE_STATE \
    const void* ComposeEvent_base; \
    int32_t ComposeEvent_code = -1; \
    uint32_t ComposeEvent_runs;
#define COMPOSE_EVENTCODE_BEGIN(ctx, codeIndex) \
    const void* composeEventBase_ = ComposeEvent_base; \
    int32_t composeEventCode_ = ComposeEvent_code; \
    ComposeEvent_base = (ctx)->callStack; \
    ComposeEvent_runs++; \
    ComposeEvent_code = (codeIndex)
#define COMPOSE_EVENTCODE_END() \
    do { \
        ComposeEvent_base = composeEventBase_; \
        ComposeEvent_code = composeEventCode_; \
    } while (0)

// The site by the marker: no event's code runs (-1), the call under way is the event's own (no frame above the
// event's base), or the frame right above the base was pushed by the event's own call. Frames that do not stand on
// the base are no site.
static inline bool ComposeEvent_siteByMarker(const VMContext* ctx, ComposeEventSite* site) {
    const CallFrame* frame = ctx->callStack;
    site->code = -1;
    site->at = site->depth = site->end = 0;
    site->bytecode = nullptr;
    if (0 > ComposeEvent_code) return false;
    if ((const void*) frame == ComposeEvent_base) {
        site->at = ctx->ip;
        site->end = ctx->codeEnd;
        site->bytecode = ctx->bytecodeBase;
    } else {
        uint32_t n = 1;
        while (frame != nullptr && (const void*) frame->parent != ComposeEvent_base) {
            frame = frame->parent;
            n++;
        }
        if (frame == nullptr) return false;
        site->at = frame->savedIP;
        site->end = frame->savedCodeEnd;
        site->bytecode = frame->savedBytecodeBase;
        site->depth = n;
    }
    site->code = ComposeEvent_code;
    return true;
}
#else
#define COMPOSE_EVENTCODE_STATE
#define COMPOSE_EVENTCODE_BEGIN(ctx, codeIndex) ((void) 0)
#define COMPOSE_EVENTCODE_END() ((void) 0)
#endif

#endif
