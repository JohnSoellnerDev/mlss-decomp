#ifndef GUARD_STRUCT_BITS12_H
#define GUARD_STRUCT_BITS12_H

#include "global.h"

struct Bits12
{
    u8 b0 : 1;
    u8 b12 : 2;
    u8 bit3 : 1;
    u8 b4 : 1;
    u8 bit5 : 1;
    u8 hi2 : 2;
    u8 filler1[0x12 - 0x1];
    u8 low : 5;
    u8 unk12 : 1;
    u8 high : 2;
};

#endif // GUARD_STRUCT_BITS12_H
