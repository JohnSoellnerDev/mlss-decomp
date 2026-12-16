#ifndef GUARD_STRUCT_BIT1_BITS_H
#define GUARD_STRUCT_BIT1_BITS_H

#include "global.h"

struct Bit1Bits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

#endif // GUARD_STRUCT_BIT1_BITS_H
