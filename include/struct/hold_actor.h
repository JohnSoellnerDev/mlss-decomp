#ifndef GUARD_STRUCT_HOLD_ACTOR_H
#define GUARD_STRUCT_HOLD_ACTOR_H

#include "global.h"

struct HoldActor
{
    u8 filler0[0x8 - 0x0];
    struct HoldPose *pose;
    u8 fillerC[0x10 - 0xC];
    s32 childX;
    u8 filler14[0x18 - 0x14];
    s32 height;
    u8 filler1C[0x28 - 0x1C];
    struct HoldData *data;
    u8 filler2C[0x30 - 0x2C];
    struct HoldActor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 unk44; /* collision box, pixels from the base point */
    u8 unk45;
    u8 unk46;
    u8 unk47;
    u8 unk48;
    u8 unk49;
    u8 filler4A[0x4C - 0x4A];
    void (*state)(struct HoldActor *);
    u8 filler50[0x68 - 0x50];
    void (*callback)(struct HoldActor *);
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 action;
    u8 flags;
    u8 filler78;
    u8 childFlags;
    u8 filler7A[0x84 - 0x7A];
    s32 targetX;
    u8 filler88[0x8C - 0x88];
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 speed;
    u8 filler98[0x9C - 0x98];
    s32 timer;
    s32 childAngle;
    s32 childSpeed;
    u32 buttons;
    u16 step;
    u8 fillerAE[0xB2 - 0xAE];
    u16 dh;
};

#endif // GUARD_STRUCT_HOLD_ACTOR_H
