#ifndef GUARD_GFX_TILE_HEAP_H
#define GUARD_GFX_TILE_HEAP_H

#include "global.h"

struct TileHeap;

void tile_heap_free(struct TileHeap *heap, u32 blockStart);
u32 tile_heap_alloc(struct TileHeap *heap, u32 wanted);
void tile_heap_destroy(struct TileHeap *heap, u32 flags);
struct TileHeap *tile_heap_init(struct TileHeap *heap, u32 start, u32 size, u32 count);

#endif /* GUARD_GFX_TILE_HEAP_H */
