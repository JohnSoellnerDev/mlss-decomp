#ifndef GUARD_STRUCT_BEAN_SPOT_H
#define GUARD_STRUCT_BEAN_SPOT_H

#include "global.h"

struct BlockDef;

#define BEAN_SPOT_NEAR 0x80 /* room_find_bean_spot: + its number: he is near it but not right there */

/* A place in the ground where Luigi can dig up a bean. */
struct BeanSpot
{
    u8 hidden : 1; /* nothing marks it on the map; mini Mario senses it */
    u8 dug    : 1;
    u8        : 6;
    u8 tileX;
    u8 tileY;
    u8 tileZ;   /* height in half tiles */
    u16 flagId; /* FLAG_BLOCK_HIT(flagId) is set in the save once it is dug up */
    u8 filler6[0x8 - 0x6];
    struct BlockDef *def; /* its entry in the block table */
};

#endif /* GUARD_STRUCT_BEAN_SPOT_H */
