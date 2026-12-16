#ifndef GUARD_STRUCT_SPRITE_MODE_BITS_H
#define GUARD_STRUCT_SPRITE_MODE_BITS_H

#include "global.h"

struct SpriteModeBits
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 : 2;
    u8 bit5 : 1;
};

#endif // GUARD_STRUCT_SPRITE_MODE_BITS_H
