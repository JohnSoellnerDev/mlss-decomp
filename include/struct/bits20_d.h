#ifndef GUARD_STRUCT_BITS20_D_H
#define GUARD_STRUCT_BITS20_D_H

#include "global.h"

struct Bits20D
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
    u8 filler1[0x20D - 0x1];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

#endif // GUARD_STRUCT_BITS20_D_H
