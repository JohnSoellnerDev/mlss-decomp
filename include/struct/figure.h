#ifndef GUARD_STRUCT_FIGURE_H
#define GUARD_STRUCT_FIGURE_H

#include "global.h"

struct Figure
{
    u8 filler0[0x8 - 0x0];
    u8 sprite[8];
    struct Sprite *link;
    u8 filler14[0x18 - 0x14];
    s32 x;
    s32 posY;
    s32 z;
    u8 filler24[0x7E - 0x24];
    u8 ctrl;
    u8 filler7F[0x81 - 0x7F];
    u8 flags81;
    u8 filler82[0x8C - 0x82];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler98[0xA4 - 0x98];
    u32 jumpTime;
    u8 fillerA8[0xB6 - 0xA8];
    s16 dx;
    s16 dy;
    u16 stepZ;
    u8 fillerBC[0xEC - 0xBC];
    s16 anim;
    u8 fillerEE[0xF5 - 0xEE];
    s8 points;
    u8 fillerF6[0xF8 - 0xF6];
};

#endif // GUARD_STRUCT_FIGURE_H
