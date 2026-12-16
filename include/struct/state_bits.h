#ifndef GUARD_STRUCT_STATE_BITS_H
#define GUARD_STRUCT_STATE_BITS_H

#include "global.h"

struct StateBits
{
    u8 low3 : 3;
    u8 kind : 3;
    u8 top : 2;
};

#endif // GUARD_STRUCT_STATE_BITS_H
