#ifndef GUARD_STRUCT_WORLD_FLAG_BITS_H
#define GUARD_STRUCT_WORLD_FLAG_BITS_H

#include "global.h"

struct WorldFlagBits
{
    u8 low : 4;
    u8 moving : 1;
    u8 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

#endif // GUARD_STRUCT_WORLD_FLAG_BITS_H
