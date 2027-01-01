/* The heaps: blocks with a tag, taken and given back like by new and delete. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/reset_info.h"
#include "system/heap.h"
#include "system/main.h"

struct HeapBlock;

extern HeapBlock end;

/* Header in front of every heap block; the blocks of a pool form a doubly linked list in address
   order. size counts the header; bit 0 (HEAP_BLOCK_FREE) is set while the block is free. tag names
   the block's owner (4 chars, not terminated). */
struct HeapBlock
{
    HeapBlock *prev;
    HeapBlock *next;
    u32 size;
    u8 tag[4];
};

#define HEAP_BLOCK_FREE 1

#define IWRAM_HEAP      (&end) /* behind the variables */
#define IWRAM_HEAP_SIZE (gUnpackStackTop - UNPACK_STACK_SIZE - (u32)IWRAM_HEAP)
#define EWRAM_HEAP      ((HeapBlock *)(EWRAM_START + 0xC80)) /* behind what has a fixed place */
#define EWRAM_HEAP_SIZE (EWRAM_END - sizeof(gResetInfo) - (u32)EWRAM_HEAP)

/* Makes both heaps one free block each: heap 0 in IWRAM, heap 1 in EWRAM. Between heap 0 and the other stacks
   there is room for the stack of the unpack task. */
void init_heaps(void)
{
    CpuFill32(0, IWRAM_HEAP, IWRAM_HEAP_SIZE);
    IWRAM_HEAP->prev = NULL;
    IWRAM_HEAP->next = NULL;
    IWRAM_HEAP->size = IWRAM_HEAP_SIZE | HEAP_BLOCK_FREE;

    for (s32 k = 0; k < 4; k++)
        IWRAM_HEAP->tag[k] = "FREE"[k];

    CpuFill32(0, EWRAM_HEAP, EWRAM_HEAP_SIZE);
    EWRAM_HEAP->prev = NULL;
    EWRAM_HEAP->next = NULL;
    EWRAM_HEAP->size = EWRAM_HEAP_SIZE | HEAP_BLOCK_FREE;

    for (s32 k = 0; k < 4; k++)
        EWRAM_HEAP->tag[k] = "FREE"[k];
}

/* Frees a block and merges it with free neighbours. */
void heap_free(void *p)
{
    if (p == NULL)
        return;

    HeapBlock *blk = (HeapBlock *)p - 1;
    HeapBlock *prev = blk->prev;
    HeapBlock *next = blk->next;
    blk->size |= HEAP_BLOCK_FREE;

    for (s32 k = 0; k < 4; k++)
        blk->tag[k] = "FREE"[k];

    if (next != NULL && (next->size & HEAP_BLOCK_FREE) != 0)
    {
        blk->size += next->size & ~1;
        blk->next = next->next;
        if (blk->next != NULL)
            blk->next->prev = blk;
    }

    if (prev != NULL && (prev->size & HEAP_BLOCK_FREE) != 0)
    {
        prev->size += blk->size & ~1;
        prev->next = blk->next;
        if (prev->next != NULL)
            prev->next->prev = prev;
    }
}

/* Takes the first free block that is large enough from a heap (enum HeapPool) and splits it if more than
   16 bytes would be left over. Returns NULL if nothing fits. */
void *heap_alloc_block(u32 pool, u32 size, const char *tag)
{
    /* a request for zero bytes gets no block */
    if (size == 0)
        return NULL;

    /* the heap is EWRAM, or IWRAM for HEAP_IWRAM */
    HeapBlock *block = EWRAM_HEAP;
    if (pool == HEAP_IWRAM)
        block = IWRAM_HEAP;

    /* sizes are rounded up to whole words */
    size = (size + 3) & ~3;

    /* walk the blocks in order, from the first one */
    do
    {
        u32 blockSize = block->size;

        /* only free blocks are candidates */
        if ((blockSize & HEAP_BLOCK_FREE) != 0)
        {
            u32 total;
            u32 needed;

            /* the size plus the block's header */
            needed = total = size + sizeof(HeapBlock);

            /* the block is big enough: it is taken */
            if (blockSize >= total)
            {
                blockSize &= ~HEAP_BLOCK_FREE;
                if (blockSize > size + 2 * sizeof(HeapBlock))
                {
                    HeapBlock *next;

                    /* split: the rest becomes a free block right after this one */
                    HeapBlock *rest = (HeapBlock *)((u8 *)block + total);
                    u32 left = blockSize - sizeof(HeapBlock);

                    rest->size = (left - size) | HEAP_BLOCK_FREE;
                    rest->prev = block;
                    rest->next = next = block->next;

                    /* the free block is tagged FREE */
                    for (s32 k = 0; k < 4; k++)
                        rest->tag[k] = "FREE"[k];

                    /* the block after it points back to the new one */
                    if (next != NULL)
                        next->prev = rest;

                    /* the taken block is now just big enough; the rest follows it */
                    block->size = needed;
                    block->next = rest;
                }
                else
                {
                    block->size = blockSize;
                }

                /* the block takes the caller's tag */
                for (s32 k = 0; k < 4; k++)
                    block->tag[k] = tag[k];

                /* the memory starts right after the block's header */
                return block + 1;
            }
        }

        /* no fit here: go on to the next block */
        block = block->next;
    } while (block != NULL);

    return NULL;
}

/* The heap to take the memory from (pool), a tag for its block; clear: filled with zeros */
void *operator new(size_t size, u32 pool, const char *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);

    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }

    return block;
}

void *operator new[](size_t size, u32 pool, const char *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);

    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }

    return block;
}

void operator delete(void *block)
{
    heap_free(block);
}

void operator delete[](void *block)
{
    heap_free(block);
}
