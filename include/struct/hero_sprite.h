#ifndef GUARD_STRUCT_HERO_SPRITE_H
#define GUARD_STRUCT_HERO_SPRITE_H

#include "global.h"

/* The sprite of a hero's body (HeroBody.sprite). */
struct HeroSprite
{
    u16 unk0;
    s16 unk2;
    u8 filler4[0x6 - 0x4];
    u16 scale; /* 0x100 is normal size */
    u8 filler8[0xC - 0x8];
    u16 rotation;
    u16 unkE;
    u8 filler10;
    u8 mirror;
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F;
    u8 frame;
    u8 unk21; /* current animation (set by obj_load_record) */
    u8 filler22;
    u8 unk23;
    u8 filler24[0x30 - 0x24];
    struct TileList *tiles;
};

#endif // GUARD_STRUCT_HERO_SPRITE_H
