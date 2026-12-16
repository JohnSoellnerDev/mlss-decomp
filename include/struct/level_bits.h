#ifndef GUARD_STRUCT_LEVEL_BITS_H
#define GUARD_STRUCT_LEVEL_BITS_H

#include "global.h"

/* World.b2BF bits 6-7 */
struct LevelBits
{
    u8 lo : 2;
    u8 hi : 2;
    u8 : 2;
    u8 level : 2;
};

#endif // GUARD_STRUCT_LEVEL_BITS_H
