#ifndef GUARD_STRUCT_HALF_BIT4_H
#define GUARD_STRUCT_HALF_BIT4_H

#include "global.h"

struct HalfBit4
{
    u16 lo : 4;
    u16 bit4 : 1;
    u16 hi : 11;
};

#endif // GUARD_STRUCT_HALF_BIT4_H
