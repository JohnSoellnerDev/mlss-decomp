#ifndef GUARD_STRUCT_PAIR_ACTION_BITS_H
#define GUARD_STRUCT_PAIR_ACTION_BITS_H

#include "global.h"

struct PairActionBits
{
    u8 lo2 : 2;
    u8 action : 3;
    u8 hi3 : 3;
};

#endif // GUARD_STRUCT_PAIR_ACTION_BITS_H
