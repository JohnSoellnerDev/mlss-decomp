#ifndef GUARD_STRUCT_MOTION_OBJ_H
#define GUARD_STRUCT_MOTION_OBJ_H

#include "global.h"

struct MotionObj
{
    u8 filler0[0x4 - 0x0];
    s32 x;
    s32 y;
    u8 fillerC[0x10 - 0xC];
    s32 unk10;
    u16 unk14;
    u16 unk16;
    u16 unk18;
    u16 unk1A;
    u16 unk1C;
    u16 unk1E;
    u16 unk20;
    u16 unk22;
    u8 unk24;
    u8 filler25[0x30 - 0x25];
    struct MotionClass *cls30;
    struct ChildSprite *child34;
    s32 unk38;
    s32 unk3C;
    u8 filler40[0x79 - 0x40];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 motionProgress; /* how much of index one frame of motion_step covers */
    s32 index; /* motion left to the target: 0 = arrived */
    s32 tgtX; /* where the motion ends */
    s32 tgtY;
    s32 tgtH;
};

#endif // GUARD_STRUCT_MOTION_OBJ_H
