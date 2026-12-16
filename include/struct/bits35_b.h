#ifndef GUARD_STRUCT_BITS35_B_H
#define GUARD_STRUCT_BITS35_B_H

#include "global.h"

struct Bits35B
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
    u8 filler1[0x35B - 0x1];
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_BITS35_B_H
