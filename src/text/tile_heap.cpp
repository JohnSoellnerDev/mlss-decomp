/* A heap of tiles in VRAM: taking and giving back runs of tiles. */

#include "global.h"
#include "gfx/tile_heap.h"
#include "struct/text_obj.h"
#include "system/heap.h"
#include "system/ram_routines.h"

/* Frees the block at blockStart and joins it with the free blocks before and behind it. The program hangs if
 * there is no such block. */
void TileHeap::release(u8 *blockStart)
{
    struct TileHeapBlock *prev;
    struct TileHeapBlock *block;
    struct TileHeapBlock *next;
    u32 size;

    prev = NULL;
    for (block = used; block != NULL && block->start != blockStart; block = block->next)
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
        used = block->next;

    prev = NULL;
    for (next = free; next != NULL && next->start <= blockStart; next = next->next)
        prev = next;

    if (prev != NULL)
        prev->next = block;
    else
        free = block;

    block->next = next;
    if (next != NULL)
    {
        size = block->size;
        if (block->start + size == next->start)
        {
            block->size = size + next->size;
            block->next = next->next;
            next->next = spare;
            spare = next;
        }
    }

    if (prev != NULL && prev->start + prev->size == block->start)
    {
        prev->size = prev->size + block->size;
        prev->next = block->next;
        block->next = spare;
        spare = block;
    }
}

/* Makes a heap of `size` bytes at `start` with records for `count` blocks. */
TileHeap::TileHeap(u32 start, u32 size, u32 count)
{
    struct TileHeapBlock *desc;
    u32 bytes;

    records = NULL;
    used = NULL;

    if (size != 0 && count != 0)
    {
        bytes = count * sizeof(struct TileHeapBlock);
        records = heap_alloc_block(1, bytes, "AMBW");
        gMemFill(0, records, bytes);
        free = records;
        records->next = NULL;
        records->start = (u8 *)start;
        records->size = size;

        count--;
        if (count == 0)
        {
            spare = NULL;
        }
        else
        {
            count--;
            desc = &records[count];
            spare = desc;

            while (count != 0)
            {
                count--;
                desc->next = &records[count];
                desc = desc->next;
            }

            desc->next = NULL;
        }
    }
}

TileHeap::~TileHeap()
{
    if (records != NULL)
    {
        heap_free(records);
        records = NULL;
    }
}

/* Allocates `wanted` bytes: a free block of that size, otherwise the end of the first larger one. Returns the
 * start of the block, 0 if there is none. */
u8 *TileHeap::alloc(u32 wanted)
{
    struct TileHeapBlock *larger;
    struct TileHeapBlock *prev;
    struct TileHeapBlock *block;
    u32 blockSize;

    if (spare == NULL)
        return NULL;

    larger = NULL;
    prev = NULL;
    for (block = free; block != NULL; block = block->next)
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
                free = block->next;

            block->next = used;
            used = block;
            return block->start;
        }

        prev = block;
    }

    if (larger != NULL)
    {
        block = spare;
        block->size = wanted;
        larger->size -= wanted;
        block->start = larger->start + larger->size;
        spare = block->next;
        block->next = used;
        used = block;
        return block->start;
    }

    return NULL;
}
