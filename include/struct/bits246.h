#ifndef GUARD_STRUCT_BITS246_H
#define GUARD_STRUCT_BITS246_H

#include "global.h"

struct Bits246
{
    u8 lo2 : 2;
    u8 mid3 : 3;
    u8 hi3 : 3;
    u8 filler1[0x246 - 0x1];
    u8 lo2_2 : 2;
    u8 mid3_2 : 3;
    u8 hi3_2 : 3;
};

#endif // GUARD_STRUCT_BITS246_H
