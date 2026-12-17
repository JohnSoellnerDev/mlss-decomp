#ifndef GUARD_STRUCT_ACTOR_BODY_H
#define GUARD_STRUCT_ACTOR_BODY_H

#include "global.h"
#include "struct/actor_part.h"
#include "struct/body_ground.h"

struct ActorBody
{
    u8 filler0[0x4 - 0x0];
    struct SpriteNode *node;
    struct ActorSprite *sprite;
    struct SpriteNode *parts;
    s32 x;
    s32 y;
    s32 z;
    s16 timerA;
    s16 timerB;
    s16 timerC;
    u8 filler22[0x28 - 0x22];
    struct ActorPart *data;
    struct ActorBody *partner;
    struct ActorBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44;
    s8 unk45;
    u8 filler46[0x4C - 0x46];
    void (*state)(struct ActorBody *);
    u32 unk50;
    void (*unk54)(struct ActorBody *);
    s32 (*onHit)(struct ActorBody *, struct ActorBody *);
    void (*unk5C)(struct ActorBody *);
    void (*unk60)(struct ActorBody *);
    u8 filler64[0x6C - 0x64];
    s32 unk6C;
    u8 filler70[0x75 - 0x70];
    u8 index;
    u8 mode;
    u8 unk77;
    u8 unk78;
    u8 flags;
    u16 handle;
    u16 unk7C;
    u16 handleB;
    u8 filler80[0x84 - 0x80];
    s32 baseX;
    s32 baseY;
    struct BodyGround ground;
    u8 filler90[0x9C - 0x90];
    u32 timeLink;
    u32 unkA0;
    u32 unkA4;
    s32 tick;
    u16 wait;
    s16 vspeed;
    u8 fillerB0[0xB2 - 0xB0];
    u16 speed; /* vertical speed, 8.8 fixed point; gravity takes 0xA0 off it each frame */
};

#endif // GUARD_STRUCT_ACTOR_BODY_H
