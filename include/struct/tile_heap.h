#ifndef GUARD_STRUCT_TILE_HEAP_H
#define GUARD_STRUCT_TILE_HEAP_H

#include "global.h"

struct TileHeapBlock
{
    struct TileHeapBlock *next;
    u32 start;
    u32 size;
};

/* An allocator for a region of VRAM, the tiles of a text layer. The block records are kept outside of it. */
struct TileHeap
{
    struct TileHeapBlock *used;
    struct TileHeapBlock *free;  /* sorted by address */
    struct TileHeapBlock *spare; /* unused records */
    struct TileHeapBlock *records;
};

#endif // GUARD_STRUCT_TILE_HEAP_H
