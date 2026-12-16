#ifndef GUARD_STRUCT_SPR_BITS12_H
#define GUARD_STRUCT_SPR_BITS12_H

#include "global.h"

struct SprBits12
{
    u8 lo : 4;
    u8 b4 : 1;
    u8 hi : 3;
    u8 filler1[0x12 - 0x1];
    u8 lo1 : 1;
    u8 mode : 2;
    u8 mid2 : 2;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

#endif // GUARD_STRUCT_SPR_BITS12_H
