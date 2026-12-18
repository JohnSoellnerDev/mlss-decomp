#ifndef GUARD_STRUCT_MIRROR_BITS_H
#define GUARD_STRUCT_MIRROR_BITS_H

#include "global.h"

struct MirrorBits
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_MIRROR_BITS_H
