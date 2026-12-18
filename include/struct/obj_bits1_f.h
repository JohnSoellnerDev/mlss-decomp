#ifndef GUARD_STRUCT_OBJ_BITS1_F_H
#define GUARD_STRUCT_OBJ_BITS1_F_H

#include "global.h"

struct ObjBits1F
{
    u8 filler0[0x1F - 0x0];
    u8 c : 2;
    u8 b : 2;
    u8 a : 2;
    u8 hi : 2;
};

#endif // GUARD_STRUCT_OBJ_BITS1_F_H
