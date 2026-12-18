#ifndef GUARD_STRUCT_SLOT_SPRITE_H
#define GUARD_STRUCT_SLOT_SPRITE_H

#include "global.h"

/* A sprite parked in one of the world's two slots (update_slot_sprites); bit n of palMask set:
 *    it uses OBJ palette n. */
struct SlotSprite
{
    s16 x;
    s16 y;
    u8 filler4[0xE - 0x4];
    u16 depth; /* draw order: 0x7FFF - y, so lower sprites are drawn in front */
    u8 b0_10 : 1;
    u8 b1_5_10 : 5;
    u8 b6_7_10 : 2;
    u8 lo11 : 6;
    u8 flip : 1; /* drawn mirrored */
    u8 bit7 : 1;
    u8 b0_12 : 1;
    u8 b1_2_12 : 2;
    u8 b3_12 : 1;
    u8 b4_12 : 1;
    u8 b5_7_12 : 3;
    u8 unk13;
    u16 palMask;
    u16 animId; /* animation set: ((animBank << 12) + 0x1000) | animId */
    s32 height;
    u8 filler1C[0x1E - 0x1C];
    u8 animBank : 4;
    u8 hi1E : 4;
    u8 flags1F;
    u8 filler20;
    u8 action; /* current action in the set (sprite_set_action) */
    u8 filler22[0x29 - 0x22];
    u8 bit0_29 : 1;
    u8 bit1_29 : 1;
    u8 b2_4_29 : 3;
    u8 b5_29 : 1;
    u8 b6_7_29 : 2;
    u8 filler2A[0x38 - 0x2A];
    s32 unk38; /* another x, y, z, in 1/256 pixels */
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x5C - 0x44];
    u32 unk5C;
    u32 unk60;
};

#endif // GUARD_STRUCT_SLOT_SPRITE_H
