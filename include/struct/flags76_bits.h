#ifndef GUARD_STRUCT_FLAGS76_BITS_H
#define GUARD_STRUCT_FLAGS76_BITS_H

#include "global.h"

struct Flags76Bits
{
    u8 low : 1;
    u8 mode : 2;
    u8 mid3 : 3;
    u8 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_FLAGS76_BITS_H
