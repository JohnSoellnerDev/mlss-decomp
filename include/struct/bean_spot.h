#ifndef GUARD_STRUCT_BEAN_SPOT_H
#define GUARD_STRUCT_BEAN_SPOT_H

#include "global.h"

/* A place in the ground where Luigi can dig up a bean. */
struct BeanSpot
{
    u8 hidden : 1; /* nothing marks it on the map; mini Mario senses it */
    u8 dug : 1;
    u8 unk0_2 : 6;
    u8 tileX;
    u8 tileY;
    u8 tileZ; /* height in half tiles */
    u16 flagId; /* FLAG_BLOCK_HIT(flagId) is set in the save once it is dug up */
    u8 filler6[0x8 - 0x6];
    u8 *data; /* [0]: drop kind, [6..7]: drop table index */
};

#endif /* GUARD_STRUCT_BEAN_SPOT_H */
