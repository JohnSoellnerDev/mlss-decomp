#ifndef GUARD_STRUCT_SPRITE_FLAGS11_H
#define GUARD_STRUCT_SPRITE_FLAGS11_H

#include "global.h"

/* bit 6 of a sprite's byte +0x11 (mirrored) and its copy in a list item */
struct SpriteFlags11
{
    u32 lo6 : 6;
    u32 bit6 : 1;
    u32 bit7 : 1;
    u8 filler1[0x11 - 0x1];
    u8 lo6_2 : 6;
    u8 mirror : 1;
    u8 bit7_2 : 1;
};

#endif // GUARD_STRUCT_SPRITE_FLAGS11_H
