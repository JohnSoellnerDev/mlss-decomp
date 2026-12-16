#ifndef GUARD_STRUCT_POSE_BITS_H
#define GUARD_STRUCT_POSE_BITS_H

#include "global.h"

struct PoseBits
{
    u8 low : 1;
    u8 mode : 2;
    u8 : 3;
    u8 bit6 : 1;
    u8 top : 1;
};

#endif // GUARD_STRUCT_POSE_BITS_H
