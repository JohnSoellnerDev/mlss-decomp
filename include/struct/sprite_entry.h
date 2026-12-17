#ifndef GUARD_STRUCT_SPRITE_ENTRY_H
#define GUARD_STRUCT_SPRITE_ENTRY_H

#include "global.h"

struct SpriteEntry
{
    void *sprite;
    u16 unk4;
    u16 unk6;
    s32 y;
    u16 rotation;
    u8 fillerE[0x10 - 0xE];
    u8 filler10;
    u8 unk11;
    u8 flags; /* bit 5: taken off the sprite list (unlink_d54) */
    u8 filler13;
    s32 vx;
    s32 vy;
    u8 filler1C[0x20 - 0x1C];
    u8 frame;
    u8 anim;
    u8 filler22[0x28 - 0x22];
    struct SpriteObj *owner;
    u8 filler2C[0x38 - 0x2C];
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x7E - 0x44];
    u8 state;
    u8 filler7F[0x12D - 0x7F];
    u8 type;
    u8 filler12E[0x130 - 0x12E];
};

#endif // GUARD_STRUCT_SPRITE_ENTRY_H
