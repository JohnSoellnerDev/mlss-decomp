#ifndef GUARD_STRUCT_FLAG_BITS5_H
#define GUARD_STRUCT_FLAG_BITS5_H

#include "global.h"

struct FlagBits5
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

#endif // GUARD_STRUCT_FLAG_BITS5_H
