#ifndef GUARD_STRUCT_BIT4_BITS_H
#define GUARD_STRUCT_BIT4_BITS_H

#include "global.h"

struct Bit4Bits
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

#endif // GUARD_STRUCT_BIT4_BITS_H
