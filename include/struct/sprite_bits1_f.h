#ifndef GUARD_STRUCT_SPRITE_BITS1_F_H
#define GUARD_STRUCT_SPRITE_BITS1_F_H

#include "global.h"

/* The four 2-bit fields of a sprite's byte 0x1F. */
struct SpriteBits1F
{
    u8 filler0[0x1F - 0x0];
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 d : 2;
};

#endif // GUARD_STRUCT_SPRITE_BITS1_F_H
