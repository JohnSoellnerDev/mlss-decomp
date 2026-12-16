#ifndef GUARD_STRUCT_SPRITE_BITS12_H
#define GUARD_STRUCT_SPRITE_BITS12_H

#include "global.h"

struct SpriteBits12
{
    u8 bit0 : 1;
    u8 field1 : 2;
    u8 : 1;
    u8 bit4 : 1;
    u8 hi : 3;
};

#endif // GUARD_STRUCT_SPRITE_BITS12_H
