#ifndef GUARD_STRUCT_BITS24_H
#define GUARD_STRUCT_BITS24_H

#include "global.h"

struct Bits24
{
    u16 lo3 : 3;
    u16 mid4 : 4;
    u16 hi2 : 2;
    u16 rest : 7;
    u8 filler2[0x24 - 0x2];
    u8 low3 : 3;
    u8 rest_2 : 5;
};

#endif // GUARD_STRUCT_BITS24_H
