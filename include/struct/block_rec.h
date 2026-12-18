#ifndef GUARD_STRUCT_BLOCK_REC_H
#define GUARD_STRUCT_BLOCK_REC_H

#include "global.h"

/* Header in front of every block of the heap; the block's payload starts 0x10 bytes in. */
struct BlockRec
{
    struct BlockRec *prev; /* previous block in address order */
    struct BlockRec *next; /* next block in address order */
    u32 size; /* header + payload bytes */
    u8 kind; /* 0 when the block is free, 2 for tile data, 3 for a decoded block */
    u8 sub; /* bank the block belongs to */
    u16 id; /* record index within that bank */
};

#endif // GUARD_STRUCT_BLOCK_REC_H
