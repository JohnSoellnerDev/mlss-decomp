#ifndef GUARD_STRUCT_HOMING_SPRITE_H
#define GUARD_STRUCT_HOMING_SPRITE_H

#include "global.h"

struct HomingSprite
{
    u8 filler0[0xC - 0x0];
    u16 offsetY;
    u8 fillerE[0x11 - 0xE];
    u8 lo6 : 6;
    u8 flipX : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_HOMING_SPRITE_H
