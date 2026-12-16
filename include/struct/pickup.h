#ifndef GUARD_STRUCT_PICKUP_H
#define GUARD_STRUCT_PICKUP_H

#include "global.h"

/* A thing on the ground that one of the heroes collects (obj_behavior_e160, obj_behavior_e1a0). */
struct Pickup
{
    struct SubObj *unk00;
    s32 x;
    s32 y;
    u8 fillerC[0x14 - 0xC];
    s16 velX;
    u8 filler16[0x18 - 0x16];
    u16 velY;
    u8 filler1A[0x1C - 0x1A];
    u16 accelX;
    u8 filler1E[0x20 - 0x1E];
    u16 weight; /* added to the frame's gravity */
    u8 filler22[0x24 - 0x22];
    u8 state; /* PICKUP_* */
    u8 filler25;
    u8 collector; /* 0: hero A takes it, 1: hero B */
    u8 filler27[0x30 - 0x27];
    struct E0E0Table *klass;
    u8 filler34[0x38 - 0x34];
    s32 unk38;
    s32 unk3C;
};

#endif // GUARD_STRUCT_PICKUP_H
