/* agbcc: -fno-builtin */
/* A heap of tiles in VRAM: taking and giving back runs of tiles. */

#include "global.h"
#include "gfx/tile_heap.h"
#include "struct/text_obj.h"
#include "system/heap.h"
#include "system/ram_routines.h"

/* Frees the block at blockStart and joins it with the free blocks before and behind it. The program hangs if there is no
 * such block. */
void tile_heap_free(struct TileHeap *heap, u32 blockStart)
{
    struct TileHeapBlock *prev;
    struct TileHeapBlock *block;
    struct TileHeapBlock *next;
    u32 size;

    prev = NULL;
    for (block = heap->used; block != NULL && block->start != blockStart; block = block->next)
        prev = block;
    if (block == NULL)
    {
        while (1)
        {
        }
    }
    if (prev != NULL)
        prev->next = block->next;
    else
        heap->used = block->next;
    prev = NULL;
    for (next = heap->free; next != NULL && next->start <= blockStart; next = next->next)
        prev = next;
    if (prev != NULL)
        prev->next = block;
    else
        heap->free = block;
    block->next = next;
    if (next != NULL)
    {
        size = block->size;
        if (block->start + size == next->start)
        {
            block->size = size + next->size;
            block->next = next->next;
            next->next = heap->spare;
            heap->spare = next;
        }
    }
    if (prev != NULL && prev->start + prev->size == block->start)
    {
        prev->size = prev->size + block->size;
        prev->next = block->next;
        block->next = heap->spare;
        heap->spare = block;
    }
}

/* Allocates `wanted` bytes: a free block of that size, otherwise the end of the first larger one. Returns the start of the
 * block, 0 if there is none. */
u32 tile_heap_alloc(struct TileHeap *heap, u32 wanted)
{
    struct TileHeapBlock *larger;
    struct TileHeapBlock *prev;
    struct TileHeapBlock *block;
    u32 blockSize;

    if (heap->spare == NULL)
        return 0;
    larger = NULL;
    prev = NULL;
    for (block = heap->free; block != NULL; block = block->next)
    {
        blockSize = block->size;
        if (blockSize > wanted)
        {
            if (larger == NULL)
                larger = block;
        }
        else if (blockSize == wanted)
        {
            if (prev != NULL)
                prev->next = block->next;
            else
                heap->free = block->next;
            block->next = heap->used;
            heap->used = block;
            return block->start;
        }
        prev = block;
    }
    if (larger != NULL)
    {
        block = heap->spare;
        block->size = wanted;
        larger->size -= wanted;
        block->start = larger->start + larger->size;
        heap->spare = block->next;
        block->next = heap->used;
        heap->used = block;
        return block->start;
    }
    return 0;
}

void tile_heap_destroy(struct TileHeap *heap, u32 flags)
{
    if (heap->records != NULL)
    {
        heap_free(heap->records);
        heap->records = NULL;
    }
    if (flags & 1)
        heap_delete(heap);
}

extern u8 gHeapTagTileHeapBlocks[];

/* Makes a heap of `size` bytes at `start` with records for `count` blocks. */
struct TileHeap *tile_heap_init(struct TileHeap *heap, u32 start, u32 size, u32 count)
{
    struct TileHeapBlock *desc;
    u32 bytes;

    heap->records = NULL;
    heap->used = NULL;
    if (size != 0 && count != 0)
    {
        bytes = count * sizeof(struct TileHeapBlock);
        heap->records = heap_alloc_block(1, bytes, gHeapTagTileHeapBlocks);
        MEM_FILL(0, heap->records, bytes);
        heap->free = heap->records;
        heap->records->next = NULL;
        heap->records->start = start;
        heap->records->size = size;
        count--;
        if (count == 0)
        {
            heap->spare = NULL;
        }
        else
        {
            count--;
            desc = &heap->records[count];
            heap->spare = desc;
            while (count != 0)
            {
                count--;
                desc->next = &heap->records[count];
                desc = desc->next;
            }
            desc->next = NULL;
        }
    }
    return heap;
}
