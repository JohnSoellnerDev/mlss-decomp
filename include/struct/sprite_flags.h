#ifndef GUARD_STRUCT_SPRITE_FLAGS_H
#define GUARD_STRUCT_SPRITE_FLAGS_H

#include "global.h"

struct SpriteFlags
{
    u8 filler0[0x12 - 0x0];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 high : 3;
    u8 filler13[0x1F - 0x13];
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 b45 : 2;
    u8 b67 : 2;
};

#endif // GUARD_STRUCT_SPRITE_FLAGS_H
