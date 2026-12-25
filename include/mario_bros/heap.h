#ifndef GUARD_MARIO_BROS_HEAP_H
#define GUARD_MARIO_BROS_HEAP_H

#include "global.h"

/* A heap of blocks that follow each other. Every block begins with a halfword: its size in bytes, bit 0 set
 * while it is used; HEAP_END follows the last one. */
#define HEAP_BLOCK_USED 1
#define HEAP_END        0xFFFF

struct MbHeap
{
    /* 00 */ u16 *firstFree; /* where the search for a free block begins */
    /* 04 */ u16 size;
    /* 06 */ u8 unused6; /* these two are only cleared */
    /* 07 */ u8 unused7;
    /* 08 */ u16 blocks[2];
};

void mb_heap_init(struct MbHeap *heap, u32 size);
void *mb_heap_alloc(struct MbHeap *heap, u32 size);
void mb_heap_free(struct MbHeap *heap, void *memory);
void mb_heap_coalesce(struct MbHeap *heap);

#endif /* GUARD_MARIO_BROS_HEAP_H */
