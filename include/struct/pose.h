#ifndef GUARD_STRUCT_POSE_H
#define GUARD_STRUCT_POSE_H

#include "global.h"

/* The actor's animated sprite, stepped by sprite_step_e6a0. */
struct Pose
{
    u8 filler0[0x2 - 0x0];
    s16 unk2;
    u8 filler4[0x6 - 0x4];
    s16 unk6;
    u8 filler8[0xA - 0x8];
    s16 unkA;
    u16 unkC;
    u16 unkE;
    u8 filler10;
    u8 flags11;
    u8 flags; /* see struct PoseMode */
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F;
    u8 result; /* animation speed per step */
    u8 waitFlag21;
    u8 filler22;
    u8 count; /* current frame of the animation */
    u8 filler24[0x40 - 0x24];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler4C[0x54 - 0x4C];
    s32 unk54;
    u8 filler58[0xBA - 0x58];
    u16 unkBA;
    u8 fillerBC[0xE4 - 0xBC];
    struct Frame *frame;
    u8 fillerE8[0x111 - 0xE8];
    u8 status111;
    u8 filler112[0x114 - 0x112];
};

#endif // GUARD_STRUCT_POSE_H
