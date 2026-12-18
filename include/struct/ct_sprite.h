#ifndef GUARD_STRUCT_CT_SPRITE_H
#define GUARD_STRUCT_CT_SPRITE_H

#include "global.h"

struct CtSprite
{
    u8 filler0[0x12 - 0x0];
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 frame20;
};

#endif // GUARD_STRUCT_CT_SPRITE_H
