/* The heap of Mario Bros.: first fit, free neighbours are joined when a block alone is too small */

#include "mario_bros/heap.h"

void mb_heap_init(struct MbHeap *heap, u32 size)
{
    u16 *block = heap->blocks;
    u16 *end = (u16 *)((u8 *)block + (size - 10));

    *block = (size - 12) & ~HEAP_BLOCK_USED;
    *end = HEAP_END;
    heap->firstFree = block;
    heap->size = size - 8;
    heap->unused6 = 0;
    heap->unused7 = 0;
}

/* Memory for size bytes, or NULL. If size is a multiple of 4, so is the address: the halfword in front of it
 * that is left over becomes an empty block. */
void *mb_heap_alloc(struct MbHeap *heap, u32 size)
{
    s32 aligned = false;
    u32 needed;
    u16 *block;
    u32 length; /* of the block with its header */

    if (!(size & 3))
        aligned = true;

    size = (size + 1) & ~1;
    needed = size + 2;
    if (needed > heap->size)
        return NULL;

    block = heap->blocks;
    if (heap->firstFree)
        block = heap->firstFree;

    while (*block != HEAP_END)
    {
        u32 usable;
        u16 *next;

        length = (*block & ~HEAP_BLOCK_USED) + 2;

        if (aligned)
        {
            usable = length;
            if (!((u32)block & 3))
                usable = length - 2;
        }
        else
        {
            usable = length;
        }

        next = (u16 *)((u8 *)block + length);

        if (!(*block & HEAP_BLOCK_USED))
        {
            if (needed > usable && !(*next & HEAP_BLOCK_USED))
            {
                do
                {
                    u32 more = (*next & ~HEAP_BLOCK_USED) + 2;

                    length += more;
                    usable += more;
                    next = (u16 *)((u8 *)block + length);
                } while (needed > usable && !(*next & HEAP_BLOCK_USED));

                *block = (length - 2) & ~HEAP_BLOCK_USED;
            }

            if (needed <= usable)
            {
                u32 restLength;
                u16 *rest;

                if (aligned && ((u32)(block + 1) & 3))
                {
                    rest = block + 1;

                    restLength = length - 2;
                    if (needed <= restLength)
                    {
                        block[0] = 0;
                        block[1] = (length - 4) & ~HEAP_BLOCK_USED;
                        block = rest;
                        length = restLength;
                        usable = length;
                    }
                }

                if (needed <= usable)
                {
                    if (needed < length)
                    {
                        rest = (u16 *)((u8 *)block + needed);
                        restLength = length - needed;
                        *rest = (restLength - 2) & ~HEAP_BLOCK_USED;
                        if (heap->firstFree > rest)
                            heap->firstFree = rest;
                    }

                    *block = size | HEAP_BLOCK_USED;
                    return block + 1;
                }
            }
        }

        block = next;
    }

    return NULL;
}

void mb_heap_free(struct MbHeap *heap, void *memory)
{
    if (memory)
    {
        u16 *block = (u16 *)memory - 1;

        if (*block & HEAP_BLOCK_USED)
        {
            u32 size = *block & ~HEAP_BLOCK_USED;

            *block = size;
            if (heap && (heap->firstFree > block || !heap->firstFree))
                heap->firstFree = block;
        }
    }
}

/* Joins all free neighbours and lets the search begin at the first free block. */
void mb_heap_coalesce(struct MbHeap *heap)
{
    u16 *firstFree = NULL;
    u16 *block = heap->blocks;

    while (*block != HEAP_END)
    {
        u32 length;
        u16 *next;

        length = (*block & ~HEAP_BLOCK_USED) + 2;
        next = (u16 *)((u8 *)block + length);

        if (!(*block & HEAP_BLOCK_USED))
        {
            if (!(*next & HEAP_BLOCK_USED))
            {
                do
                {
                    length += (*next & ~HEAP_BLOCK_USED) + 2;
                    next = (u16 *)((u8 *)block + length);
                } while (!(*next & HEAP_BLOCK_USED));

                *block = (length - 2) & ~HEAP_BLOCK_USED;
            }

            if (!firstFree)
                firstFree = block;
        }

        block = next;
    }

    heap->firstFree = firstFree;
}
