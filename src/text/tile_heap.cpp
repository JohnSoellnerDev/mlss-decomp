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
    TileHeapBlock *block;
    TileHeapBlock *next;
    TileHeapBlock *prev = NULL;

    /* find the block in use that starts here */
    for (block = used; block != NULL && block->start != blockStart; block = block->next)
        prev = block;

    if (block == NULL)
    {
        while (1)
        {
        }
    }

    /* the block leaves the used list */
    if (prev != NULL)
        prev->next = block->next;
    else
        used = block->next;

    prev = NULL;

    /* the free list is sorted by start: find the place for this block */
    for (next = free; next != NULL && next->start <= blockStart; next = next->next)
        prev = next;

    if (prev != NULL)
        prev->next = block;
    else
        free = block;

    block->next = next;

    /* a free block behind this one: they may join */
    if (next != NULL)
    {
        /* this block and the free one behind it touch: they join */
        if (block->start + block->size == next->start)
        {
            block->size += next->size;
            block->next = next->next;
            next->next = spare;
            spare = next;
        }
    }

    /* the free block before touches it: they join too */
    if (prev != NULL && prev->start + prev->size == block->start)
    {
        prev->size += block->size;
        prev->next = block->next;
        block->next = spare;
        spare = block;
    }
}

/* Makes a heap of `size` bytes at `start` with records for `count` blocks. */
TileHeap::TileHeap(u32 start, u32 size, u32 count)
{
    records = NULL;
    used = NULL;

    /* an empty heap has no records */
    if (size != 0 && count != 0)
    {
        u32 bytes = count * sizeof(TileHeapBlock);

        records = heap_alloc_block(1, bytes, "AMBW");
        gMemFill(0, records, bytes);
        free = records;

        /* the first record covers the whole heap, and it is free */
        records->next = NULL;
        records->start = (u8 *)start;
        records->size = size;

        /* the other records are chained into a list of spare records */
        count--;
        if (count == 0)
        {
            spare = NULL;
        }
        else
        {
            count--;
            TileHeapBlock *desc = &records[count];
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
    TileHeapBlock *block;

    /* no spare block record left: nothing is allocated */
    if (spare == NULL)
        return NULL;

    TileHeapBlock *larger = NULL;
    TileHeapBlock *prev = NULL;

    /* an exact fit is taken at once; otherwise the first larger block */
    for (block = free; block != NULL; block = block->next)
    {
        u32 blockSize = block->size;

        /* a larger block: the first one is kept for splitting */
        if (blockSize > wanted)
        {
            if (larger == NULL)
                larger = block;
        }
        else if (blockSize == wanted)
        {
            /* an exact fit: the block moves to the used list */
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

    /* no exact fit: the new block takes the end of the larger one */
    if (larger != NULL)
    {
        /* the new block comes from the spare records */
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
