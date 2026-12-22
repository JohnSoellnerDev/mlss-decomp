#ifndef GUARD_STRUCT_PAIR_SPRITE_H
#define GUARD_STRUCT_PAIR_SPRITE_H

#include "global.h"

/* PairSprite.flags12 as bits */
struct PairSpriteFlags12Bits
{
    u8 unused0 : 1;
    u8 mode : 2;
    u8 unused3 : 1;
    u8 bit4 : 1;
    u8 unused5 : 3;
} __attribute__((packed));

union PairSpriteFlags12Byte
{
    u8 byte;
    struct PairSpriteFlags12Bits bits;
} __attribute__((packed));

#endif // GUARD_STRUCT_PAIR_SPRITE_H
