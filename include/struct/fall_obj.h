#ifndef GUARD_STRUCT_FALL_OBJ_H
#define GUARD_STRUCT_FALL_OBJ_H

#include "global.h"

struct FallObj
{
    u16 unk00;
    u8 filler2[0x4 - 0x2];
    struct Sprite *unk04;
    struct FallRecord *rec;
    u32 *data;
    u8 filler10[0x12 - 0x10];
    s16 posX;
    s16 posY;
    s16 posZ;
    u16 vy;
    u8 filler1A;
    u8 flags;
    u32 unk1C;
    u16 accelY;
    u8 filler22[0x24 - 0x22];
    u8 state;
    u8 filler25[0x30 - 0x25];
    struct MotionClass *cls30;
    u8 filler34[0x36 - 0x34];
    u16 timer;
    s32 groundY;
    struct SprBits12 *marker;
    struct SprBits12 *landing;
};

#endif // GUARD_STRUCT_FALL_OBJ_H
