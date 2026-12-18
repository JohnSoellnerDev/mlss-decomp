#ifndef GUARD_STRUCT_PAIR_MODE_BITS_H
#define GUARD_STRUCT_PAIR_MODE_BITS_H

#include "global.h"

struct PairModeBits
{
    u8 lo2 : 2;
    u8 mode : 3;
    u8 hi3 : 3;
} __attribute__((packed));

#endif // GUARD_STRUCT_PAIR_MODE_BITS_H
