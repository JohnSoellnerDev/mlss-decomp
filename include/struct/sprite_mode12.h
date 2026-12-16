#ifndef GUARD_STRUCT_SPRITE_MODE12_H
#define GUARD_STRUCT_SPRITE_MODE12_H

#include "global.h"

/* Sprite byte 0x12, bits 1-2: its drawing mode. */
struct SpriteMode12
{
    u8 bit0 : 1;
    u8 mode : 2;
    u32 bit3 : 1;
    u32 bit4 : 1;
    u32 hi : 3;
    u8 filler1[0x12 - 0x1];
    u8 bit0_2 : 1;
    u8 mode_2 : 2;
    u8 rest : 5;
};

#endif // GUARD_STRUCT_SPRITE_MODE12_H
