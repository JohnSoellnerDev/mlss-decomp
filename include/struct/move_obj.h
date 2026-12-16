#ifndef GUARD_STRUCT_MOVE_OBJ_H
#define GUARD_STRUCT_MOVE_OBJ_H

#include "global.h"

struct MoveObj
{
    u8 filler0[0x2 - 0x0];
    u8 heading;
    u8 pitch;
    u8 filler4[0xC - 0x4];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;
    u8 filler1C[0x7C - 0x1C];
    u16 rate;
    u16 timer;
    u8 filler80[0x84 - 0x80];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler90[0x94 - 0x90];
    s32 phase;
    s32 unk98;
    u8 filler9C[0xAE - 0x9C];
    s16 velX;
    s16 velY;
    s16 velH;
    u8 fillerB4[0x20D - 0xB4];
    u8 flags20D;
    u8 filler20E[0x23E - 0x20E];
    u16 moveSpeed;
    u8 filler240[0x242 - 0x240];
    s16 stepX;
    s16 stepY;
    u8 filler246[0x2B5 - 0x246];
    u8 moveFlags;
    u8 filler2B6;
    u8 stepFlags;
    u8 filler2B8[0x2BC - 0x2B8];
    s32 startX;
    s32 startY;
    s32 startZ;
    u8 filler2C8[0x2CC - 0x2C8];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    s16 unk2D8;
    s16 unk2DA;
    s16 velZ;
    u16 moveTimer;
    u16 moveFrames;
    u8 filler2E2[0x2E4 - 0x2E2];
};

#endif // GUARD_STRUCT_MOVE_OBJ_H
