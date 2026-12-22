// Live responder lists (`fh` bit 1; UNDERTALE).
//
// An event slot's responders are every object with a handler for it: about 300 for a Step or an alarm slot of
// UNDERTALE, while a battle has instances of thirty or forty objects. Runner_executeEventForAll and stepFrame's alarm
// pass read every responder's instance list each time, twelve alarm slots and six or seven events a frame. With
// these lists they read only the responders that have had an instance since the list was built, in the same order.
// Measured on Old consoles: about 0.5 ms of Step per frame in Asgore's and Asriel's
// fights.
//
// The rule that makes a list safe: it always holds every responder whose instance list is not empty. A responder
// stays listed after its instances are gone (the callers skip an empty list, as they always did), and the one place
// an instance list goes from empty to not empty, Runner_addInstanceToObjectLists, tells LiveList_born first.
#ifndef Z_LIVELIST_H
#define Z_LIVELIST_H

#include <stdint.h>

// runner.c's hooks compile only where this is defined; units that take functions out of runner.c without this
// header (the host fixtures) get the full scans.
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
#define LIVELIST_ON 1

struct Runner;

// Goes up whenever an object's instance list goes from empty to not empty, and whenever the lists are thrown away. A
// caller that runs game code between two reads of a list compares it and goes back to the full scan on a change.
extern uint32_t LiveList_epoch;

// The slot's listed responders as ascending indices into ResolvedEventTable_slotEntries(table, slot), *outCount of
// them; nullptr when there is no list (out of memory, or a table too large for 16-bit indices): scan in full.
// The lists are thrown away when the runner or its room is not the one of the last call. Out of memory is logged once
// and gives no lists until then; the room change or a new runner tries again.
const uint16_t* LiveList_slot(struct Runner* runner, int32_t slot, uint32_t* outCount);

// `object`'s instance list is about to get its first instance: list it in every built list of its slots.
void LiveList_born(struct Runner* runner, int32_t object);

// Runner_free's: the lists and their identity go with the runner and its table, so a runner or table made later at
// the same addresses never reads them.
void LiveList_free(struct Runner* runner);

#endif
#endif
