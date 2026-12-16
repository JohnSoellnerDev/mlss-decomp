#ifndef GUARD_STRUCT_SPRITE_RECORD_H
#define GUARD_STRUCT_SPRITE_RECORD_H

#include "global.h"

struct SpriteRecord
{
    u16 x;
    u16 y;
    u8 filler4[0xE - 0x4];
    u16 unkE;
    u8 filler10;
    u8 flags11; /* 0x40: facing left (mirrors the box in X) */
    u8 unk12;
    u8 filler13[0x1F - 0x13];
    u8 flags1F;
};

#endif // GUARD_STRUCT_SPRITE_RECORD_H
