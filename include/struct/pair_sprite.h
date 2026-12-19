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

/* What a part's sprite (PairPart.sprite) and record (PairPart.rec) point at. */
struct PairSprite
{
    s16 posX;
    s16 posY;
    s16 half4;
    s16 half6;
    u8 filler8[0x12 - 0x8];
    union PairSpriteFlags12Byte flags12;
    u8 filler13[0x1F - 0x13];
    u8 flags1F;
    u8 prio20;
    u8 byte21; /* record group, see pair_state_a_49_4c */
    u8 filler22;
    u8 unk23;
    u8 filler24[0x2A - 0x24];
    s16 unk2A;
};

#endif // GUARD_STRUCT_PAIR_SPRITE_H
