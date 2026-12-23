/* The heaps: blocks with a tag, taken and given back like by new and delete. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "system/heap.h"
#include "system/main.h"

extern struct HeapBlock gHeapBase;
extern u8 gHeapInitTags[];
extern struct HeapBlock end;
extern const u8 gHeapTagBootFree[];

/* Header in front of every heap block; the blocks of a pool form a doubly linked list in address
   order. size counts the header; bit 0 (HEAP_BLOCK_FREE) is set while the block is free. tag names
   the block's owner (4 chars, not terminated). */
struct HeapBlock
{
    struct HeapBlock *prev;
    struct HeapBlock *next;
    u32 size;
    u8 tag[4];
};

#define HEAP_BLOCK_FREE 1
#define HEAP_FREE_TAG gHeapTagBootFree /* tag of a free block */

/* Makes both heaps one free block each: heap 0 in IWRAM, heap 1 in EWRAM. Between heap 0 and the other stacks
   there is room for the stack of the unpack task. */
void init_heaps(void)
{
    u32 fill;
    struct HeapBlock *heap;
    const u32 *top;
    u32 start;
    u8 tag0;
    u8 tag1;
    u8 tag2;
    u8 tag3;

    fill = 0;
    heap = &end;
    top = &gUnpackStackTop;
    start = (u32)heap + UNPACK_STACK_SIZE;
    cpu_set(&fill, heap, CPU_SET_SRC_FIXED | CPU_SET_32BIT | ((*top - start) / 4 & 0x1FFFFF));
    heap->prev = NULL;
    heap->next = NULL;
    heap->size = (*top - start) | HEAP_BLOCK_FREE;
    tag0 = heap->tag[0] = HEAP_FREE_TAG[0];
    tag1 = heap->tag[1] = HEAP_FREE_TAG[1];
    tag2 = heap->tag[2] = HEAP_FREE_TAG[2];
    tag3 = heap->tag[3] = HEAP_FREE_TAG[3];
    CpuFillFrom(fill, 0, &gHeapBase, 0x3F378);
    gHeapBase.prev = NULL;
    gHeapBase.next = NULL;
    gHeapBase.size = 0x3F378 | HEAP_BLOCK_FREE;
    gHeapInitTags[0] = tag0;
    gHeapInitTags[1] = tag1;
    gHeapInitTags[2] = tag2;
    gHeapInitTags[3] = tag3;
}

/* Frees a block and merges it with free neighbours. */
void heap_free(void *p)
{
    struct HeapBlock *blk;
    struct HeapBlock *prev;
    struct HeapBlock *next;
    struct HeapBlock *after;
    s32 k;

    if (p == NULL)
        return;
    blk = (struct HeapBlock *)p - 1;
    prev = blk->prev;
    next = blk->next;
    blk->size = blk->size | HEAP_BLOCK_FREE;
    for (k = 0; k < 4; k++)
        blk->tag[k] = HEAP_FREE_TAG[k];
    if (next != NULL && (next->size & HEAP_BLOCK_FREE) != 0)
    {
        blk->size = blk->size + (next->size & ~1);
        after = next->next;
        blk->next = after;
        if (after != NULL)
            after->prev = blk;
    }
    if (prev != NULL && (prev->size & HEAP_BLOCK_FREE) != 0)
    {
        prev->size = prev->size + (blk->size & ~1);
        after = blk->next;
        prev->next = after;
        if (after != NULL)
            after->prev = prev;
    }
}

/* Takes the first free block that is large enough from a heap (0: IWRAM, 1: EWRAM) and splits it if more than
   16 bytes would be left over. Returns NULL if nothing fits. */
void *heap_alloc_block(u32 pool, u32 size, const u8 *tag)
{
    struct HeapBlock *block;
    struct HeapBlock *rest;
    struct HeapBlock *next;
    u8 *dst;
    void *mem;
    u32 needed;
    u32 total;
    u32 blockSize;
    u32 left;
    s32 k;

    if (size == 0)
        return NULL;
    block = &gHeapBase;
    if (pool == 0)
        block = &end;
    size = (size + 3) & ~3;
    do
    {
        blockSize = block->size;
        if ((blockSize & HEAP_BLOCK_FREE) != 0)
        {
            needed = total = size + sizeof(struct HeapBlock);
            if (blockSize >= total)
            {
                blockSize &= ~HEAP_BLOCK_FREE;
                if (blockSize > size + 2 * sizeof(struct HeapBlock))
                {
                    /* split: the rest becomes a free block right after this one */
                    rest = (struct HeapBlock *)((u8 *)block + total);
                    left = blockSize - sizeof(struct HeapBlock);
                    rest->size = (left - size) | HEAP_BLOCK_FREE;
                    rest->prev = block;
                    next = block->next;
                    rest->next = next;
                    dst = block->tag;
                    mem = block + 1;
                    for (k = 0; k < 4; k++)
                        rest->tag[k] = HEAP_FREE_TAG[k];
                    if (next != NULL)
                        next->prev = rest;
                    block->size = needed;
                    block->next = rest;
                }
                else
                {
                    block->size = blockSize;
                    dst = block->tag;
                    mem = block + 1;
                }
                for (k = 0; k < 4; k++)
                    dst[k] = tag[k];
                return mem;
            }
        }
        block = block->next;
    } while (block != NULL);
    return NULL;
}

void heap_delete_array(void *block)
{
    heap_free(block);
}

void heap_delete(void *block)
{
    heap_free(block);
}

/* The game's operator new[] with a heap and a tag; clear: filled with zeros. heap_new is the one for single
   objects. */
void *heap_new_array(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);
    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }
    return block;
}

void *heap_new(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);
    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }
    return block;
}
