#ifndef GUARD_STRUCT_FACING_BITS_H
#define GUARD_STRUCT_FACING_BITS_H

#include "global.h"

struct FacingBits
{
    u8 dir : 3;
    u8 high5 : 5;
};

#endif // GUARD_STRUCT_FACING_BITS_H
