#ifndef GUARD_STRUCT_PAIR_SPR_H
#define GUARD_STRUCT_PAIR_SPR_H

#include "global.h"

/* PairSpr.flags12 as bits */
struct PairSprFlags12Bits
{
    u8 unused0 : 1;
    u8 mode : 2;
    u8 unused3 : 5;
} __attribute__((packed));

union PairSprFlags12Byte
{
    u8 byte;
    struct PairSprFlags12Bits bits;
} __attribute__((packed));

struct PairSpr
{
    u8 filler0[0x2 - 0x0];
    s16 half2;
    u16 unk4;
    s16 unk6;
    u8 filler8[0x12 - 0x8];
    union PairSprFlags12Byte flags12;
    u8 filler13[0x1F - 0x13];
    u8 flags1F;
    u8 value20;
    u8 unk21;
    u8 filler22;
    u8 unk23;
    u8 filler24[0x2A - 0x24];
    s16 unk2A;
};

#endif // GUARD_STRUCT_PAIR_SPR_H
