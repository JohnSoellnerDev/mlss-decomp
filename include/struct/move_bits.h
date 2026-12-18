#ifndef GUARD_STRUCT_MOVE_BITS_H
#define GUARD_STRUCT_MOVE_BITS_H

#include "global.h"

struct MoveBits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 hi4 : 4;
};

#endif // GUARD_STRUCT_MOVE_BITS_H
