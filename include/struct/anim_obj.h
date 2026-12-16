#ifndef GUARD_STRUCT_ANIM_OBJ_H
#define GUARD_STRUCT_ANIM_OBJ_H

#include "global.h"
#include "structs.h"

struct AnimObj
{
    u8 state;
    u8 filler1[0x4 - 0x1];
    u32 counter;
    struct AnimPic pic;
    u8 filler14[0x18 - 0x14];
    s32 unk18;
    struct SpriteObj *sprite;
    struct SpriteObj *rows[6];
    u8 filler38[0x40 - 0x38];
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u32 unk4C;
    struct AnimKeys *keys;
    u8 filler54[0x58 - 0x54];
    u32 unk58;
    u8 filler5C[0x77 - 0x5C];
    u8 flags77;
    u8 filler78[0x7E - 0x78];
    u8 ctrl;
    u8 filler7F[0xB2 - 0x7F];
    u16 stepB2;
    u8 fillerB4[0xDC - 0xB4];
    u16 unkDC;
    u16 unkDE;
    u8 fillerE0[0xE6 - 0xE0];
    u16 unkE6;
    u8 fillerE8[0xEA - 0xE8];
    u16 timer;
    s16 index;
    u8 unkEE;
    u8 fillerEF;
    u8 unkF0;
    u8 unkF1;
    u8 unkF2;
    u8 unkF3;
    u8 unkF4;
    u8 unkF5[4];
    s8 cursor;
    s8 unkFA;
    u8 unkFB;
    u8 fillerFC[0x108 - 0xFC];
    s16 unk108;
    u16 factor10A;
    u16 factor10C;
    u8 filler10E[0x118 - 0x10E];
    void *lowestPose;
    u16 factor11C;
    u16 bits;
    u8 unk120;
    u8 unk121;
    u8 flags;
    u8 filler123[0x126 - 0x123];
    u16 unk126;
    u8 unk128;
    u8 unk129;
    u8 unk12A;
    u8 filler12B;
    u8 unk12C;
    u8 filler12D[0x154 - 0x12D];
    u8 unk154[3];
    u8 unk157;
    u8 filler158[0x33C - 0x158];
    u8 animC;
    u8 filler33D[0x342 - 0x33D];
    s8 animA;
    u8 filler343;
    u8 animB;
    u8 filler345[0x350 - 0x345];
    u8 mode;
};

#endif // GUARD_STRUCT_ANIM_OBJ_H
