#ifndef GUARD_STRUCT_SPRITE_REF_H
#define GUARD_STRUCT_SPRITE_REF_H

#include "global.h"

struct SpriteRef
{
    u16 h0;
    u16 h2;
    u8 filler4[0x1F - 0x4];
    u8 flags1F;
    u8 filler20;
    u8 b21;
    u8 filler22;
    u8 b23;
    u8 filler24[0x2A - 0x24];
    u16 h2A;
};

#endif // GUARD_STRUCT_SPRITE_REF_H
