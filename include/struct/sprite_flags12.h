#ifndef GUARD_STRUCT_SPRITE_FLAGS12_H
#define GUARD_STRUCT_SPRITE_FLAGS12_H

#include "global.h"

/* Sprite.flags (byte 0x12) */
struct SpriteFlags12
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 top : 2;
    u8 filler1[0x12 - 0x1];
    u8 lo1 : 1;
    u8 unk12 : 2;
    u8 hi5 : 5;
};

#endif // GUARD_STRUCT_SPRITE_FLAGS12_H
