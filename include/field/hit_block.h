#ifndef GUARD_FIELD_HIT_BLOCK_H
#define GUARD_FIELD_HIT_BLOCK_H

#include "global.h"

struct FieldObj;

/* An entry of the room's block table: a block, or a place where a bean is buried. All in bytes, as it need
 * not be aligned. */
struct BlockDef
{
    /* 00 */ u8 kind; /* enum BlockKind */
    /* 01 */ u8 cellX;
    /* 02 */ u8 cellY;
    /* 03 */ u8 cellZ; /* bits 0-6: in half cells */

    /* The offsets in pixels from the cell, 5 bits with a sign each for x, y and z, start in the highest bit
     * of cellZ */
    /* 04 */ u8 offsets[2];
    /* 06 */ u8 drops[2]; /* the argument of drop_roll */
};

/* BlockDef.kind; 0: a block with the usual look that gives both the same */
enum BlockKind
{
    BLOCK_HIDDEN = 0x10,  /* with one of the others: out of sight until it is hit */
    BLOCK_PER_BRO = 0x20, /* gives Mario one thing and Luigi another (drop_roll) */
    BLOCK_SECOND_LOOK = 0x40,
    BEAN_SPOT = 0xA0,
    BEAN_SPOT_HIDDEN = 0xC0
};

#endif /* GUARD_FIELD_HIT_BLOCK_H */
