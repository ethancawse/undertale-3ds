#ifndef CTRPORT_CTR_EXIT_FILES_H
#define CTRPORT_CTR_EXIT_FILES_H

#include <3ds.h>

// A separate table keeps the original logger's BSS anchors and late slots.
typedef struct {
    Thread* thread;
    void (*report)(void* ctx, bool warning, const char* line);
    bool* socUp;
} CtrExitFilesLinkState;

extern const CtrExitFilesLinkState CtrExit_filesLinkState;

// The starter owns admission until the SOC status and sender handle are published.
bool CtrExitFiles_beginLink(void);
void CtrExitFiles_endLinkStart(void);
// Seals admission and checks whether an exit can proceed without link cleanup.
bool CtrExitFiles_linkDown(void);
// Only after joining the sender, or when no sender was created.
bool CtrExitFiles_closeSoc(void);

// z_leavekeep.c: _exit for the lab leaves and filesRecover, without libctru's heap unmap (live threads' stacks stay).
void CtrLeavekeep_exit(int status) __attribute__((noreturn));

#endif
