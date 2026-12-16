#ifndef GUARD_STRUCT_SPRITE_REC_H
#define GUARD_STRUCT_SPRITE_REC_H

#include "global.h"

/* Sprite record of an object (the 0x4C-byte slot records are separate): position, flags and
 * the two signed offsets added to the position when the entry is emitted. */
struct SpriteRec
{
    u16 x;
    s16 y;
    s16 unk4;
    s16 unk6;
    s16 unk8;
    s16 unkA;
    s16 unkC;
    u16 partImage;
    u8 filler10;
    u8 flags11;
    u8 bits12;
    u8 filler13[0x16 - 0x13];
    u16 recImage;
    u8 filler18[0x1E - 0x18];
    u8 palette1E;
    u8 filler1F;
    u8 anim20;
    u8 filler21[0x34 - 0x21];
    u16 unk34;
    u16 unk36;
    u8 filler38[0x3C - 0x38];
    u16 flags;
    u8 filler3E[0x42 - 0x3E];
    u8 b42;
    u8 b43;
    s32 ofsX;
    s32 ofsY;
};

#endif // GUARD_STRUCT_SPRITE_REC_H
