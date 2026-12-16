#ifndef GUARD_STRUCT_BIT5_BITS_H
#define GUARD_STRUCT_BIT5_BITS_H

#include "global.h"

struct Bit5Bits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

#endif // GUARD_STRUCT_BIT5_BITS_H
