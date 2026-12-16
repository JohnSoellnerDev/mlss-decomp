#ifndef GUARD_STRUCT_SPR_BITS11_H
#define GUARD_STRUCT_SPR_BITS11_H

#include "global.h"

struct SprBits11
{
    u8 lo : 6;
    u8 b6 : 1;
    u8 b7 : 1;
    u8 filler1[0x11 - 0x1];
    s8 lo6 : 6;
    u8 bit6 : 1;
    s8 bit7 : 1;
};

#endif // GUARD_STRUCT_SPR_BITS11_H
