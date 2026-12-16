#ifndef GUARD_STRUCT_SPRITE_PART_H
#define GUARD_STRUCT_SPRITE_PART_H

#include "global.h"

struct SpritePart
{
    u8 filler0[0x10 - 0x0];
    u8 *ptr10;
    u8 filler14[0x28 - 0x14];
    struct SpriteRing *ring;
    u8 filler2C[0x76 - 0x2C];
    u8 flags76;
    u8 index;
    u8 filler78[0x7E - 0x78];
    u8 mode;
    u8 filler7F[0x94 - 0x7F];
    s32 unk94;
    u8 filler98[0xB2 - 0x98];
    u16 unkB2;
    u8 fillerB4[0xCD - 0xB4];
    s8 unkCD;
    u8 fillerCE[0xE4 - 0xCE];
    struct PartTable *table;
    u8 fillerE8[0xF0 - 0xE8];
    struct PartRunner *runner;
    u8 fillerF4[0x110 - 0xF4];
    u8 flags110;
    u8 filler111[0x114 - 0x111];
};

#endif // GUARD_STRUCT_SPRITE_PART_H
