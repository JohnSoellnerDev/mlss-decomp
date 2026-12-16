#ifndef GUARD_STRUCT_DATA_H
#define GUARD_STRUCT_DATA_H

#include "global.h"

struct Data
{
    u8 filler0[0x38 - 0x0];
    s32 unk38;
    u8 filler3C[0x7F - 0x3C];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
    u8 filler80[0x8C - 0x80];
    s32 spawnX;
    s32 spawnY;
    s32 spawnH;
    u8 filler98[0xB4 - 0x98];
    u16 mark;
    s16 dirX;
    s16 dirY;
    u8 fillerBA[0xD8 - 0xBA];
    s32 x;
    s32 y;
    s32 ground;
    u8 fillerE4[0xEC - 0xE4];
    s16 slot;
    u8 fillerEE[0xF5 - 0xEE];
    s8 unkF5;
    u8 fillerF6[0x106 - 0xF6];
    s16 rate;
    s16 unk108;
    u8 filler10A[0x111 - 0x10A];
    u8 lock;
    u8 filler112[0x114 - 0x112];
    u32 slotValue;
    u8 filler118[0x11E - 0x118];
    u16 unk11E;
    u8 filler120[0x12D - 0x120];
    u8 kind;
    u8 filler12E[0x130 - 0x12E];
};

#endif // GUARD_STRUCT_DATA_H
