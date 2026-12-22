#pragma once
#include <stdbool.h>
#include <stdint.h>

// An underscore-named section needs an explicit NOBITS type in the ARM assembler.
#if defined(__arm__) && defined(__ELF__)
#define CTR_VERTEX_RING_BSS __attribute__((section(".bss_vertex_ring,\"aw\",%nobits @")))
#else
#define CTR_VERTEX_RING_BSS
#endif

typedef enum {
    CTR_VERTEX_BATCH, CTR_VERTEX_ASG_ROOM, CTR_VERTEX_PRESENT5, CTR_VERTEX_FLASH22,
    CTR_VERTEX_SITE_COUNT
} CtrVertexSite;

// DELTARUNE New's flower renderer already routes reserveBatch's two wait
// calls to its own vertex-ring implementation (vine_new_retain.inc).
#if !defined(ENABLE_WAD17) || !defined(CTRPORT_TARGET_N3DS)
#define CTR_VERTEX_RING_LIMIT 1
#define CTR_VERTEX_RING_CODE __attribute__((noipa, section(".text_vertex_ring")))
typedef struct {
    uint32_t start, highEnd, end;
} CtrVertexSpan;

typedef struct {
    CtrVertexSpan span[3];
    unsigned slot;
    bool limited;
} CtrVertexRing;
#endif
