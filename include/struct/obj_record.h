#ifndef GUARD_STRUCT_OBJ_RECORD_H
#define GUARD_STRUCT_OBJ_RECORD_H

#include "global.h"

/* the sprite an effect object draws */
struct ObjRecord
{
    u16 unk00;
    u16 unk02;
    u16 unk4; /* sprite x scale, 8.8 (0x100 = 1:1) */
    u16 unk6; /* sprite y scale, 8.8 (0xFF00 = flipped) */
    u8 filler8[0xC - 0x8];
    u16 unkC; /* sprite rotation angle, 8.8 in 1/256 turns */
    u16 unk0E;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
    u8 filler13[0x34 - 0x13];
    u32 model; /* first OAM node of the sprite's parts */
};

#endif // GUARD_STRUCT_OBJ_RECORD_H
