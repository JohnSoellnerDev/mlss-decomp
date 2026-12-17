#ifndef GUARD_STRUCT_BODY_H
#define GUARD_STRUCT_BODY_H

#include "global.h"

struct Body
{
    struct Body *next;
    void *unk4;
    struct SpriteEntry *sprite;
    struct OrbitNode *nodes;
    s32 x;
    s32 y;
    s32 z;
    u16 moveProgress;
    u8 filler1E[0x24 - 0x1E];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct ActorPart *data;
    struct Body *partner;
    struct Body *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    u32 state;
    u32 slot50;
    void *unk54;
    u32 slot58;
    void *unk5C;
    void *unk60;
    u8 filler64[0x68 - 0x64];
    void *unk68;
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 mode;
    u8 unk77;
    u8 flags78;
    u8 flags;
    u16 rate; /* motion start (start_motion shifts it by 8) */
    u16 speed; /* motion speed, divided by 16 when the motion is timed */
    s16 progress; /* motion progress, 0x100 = 1.0 */
    u32 unk80;
    s32 landX;
    s32 landY;
    s32 swing;
    u8 filler90[0x92 - 0x90];
    u16 arc;
    s32 motionX;
    s32 motionY;
    s32 unk9C;
    u32 unkA0;
    u32 unkA4;
    s32 unkA8;
    s16 stepLen; /* frames left to wait before the drop starts */
    u16 timer;
    s16 jumpDY;
    u16 speedZ; /* falling speed: adds to posZ each frame in fall_step_then_remove */
    u8 fillerB4[0xB8 - 0xB4];
    u16 unkB8;
    u8 fillerBA[0xC3 - 0xBA];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 fillerC6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
    u8 fillerCD[0xD0 - 0xCD];
};

#endif // GUARD_STRUCT_BODY_H
