#ifndef GUARD_STRUCT_HERO_BODY_H
#define GUARD_STRUCT_HERO_BODY_H

#include "global.h"
#include "struct/actor_part.h"
#include "struct/hero_span.h"

/* A hero's body object (body_set_pose): position in 1/256 pixels, and its hero data, whose byte
 *    at 0xF4 is the unit of its sprite in gWorld->partsByUnit. */
struct HeroBody
{
    struct HeroBody *next; /* next entry when listed in World.nodes */
    struct ChildList *list;
    struct HeroSprite *sprite;
    struct ChildNode *nodes; /* list of extra sprite parts (each node starts with its next pointer) */
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 rate;
    s16 side;
    u16 timer;
    u8 filler22[0x24 - 0x22];
    u16 count;
    u16 timer2;
    struct ActorPart *data;
    struct HeroBody *partner;
    struct HeroBody *child;
    struct HeroNode *node;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    s8 edgeBottom;
    s8 edgeTop;
    u8 filler46;
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50; /* the state run_sub_state calls each frame */
    u8 filler54[0x58 - 0x54];
    void *eventA;
    void (*unk5C)(struct HeroBody *);
    u32 unk60;
    void *eventD;
    void (*spriteCallback)(struct HeroBody *);
    void *anim;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 unk75;
    u8 mode; /* bits 1-2: 1 or 2 while the hero can still act (not knocked out) */
    u8 flags77;
    u8 unk78;
    u8 flags; /* bit 5: the current move (or progress) has finished */
    u16 handle; /* added to progress each frame (scaled by unk7C / 0x100) */
    u16 frame; /* 0x100 full speed, 0x4C slow */
    s16 progress; /* 0..0x3FFF, advanced by state_stack_advance_progress */
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    s32 centerY;
    s32 unk8C;
    u8 filler90[0x92 - 0x90];
    u16 height;
    u32 arcSpeed; /* how fast the jump arc is crossed (set by set_motion_offsets) */
    u32 unk98; /* the arc peaks at progress arcPeak * 0x4000 / arcSpeed */
    u32 place; /* hero A in the pair slides: frames left before it ends */
    s32 unkA0; /* ... and the cursor art shown over hero B while it aims (0: none) */
    s32 unkA4; /* partner roulette: cursor lit over a slot */
    s32 unkA8; /* partner roulette: 8.8 frames until the cursor blinks */
    s16 step; /* progress before the last step_motion */
    u16 unkAE; /* hero A in the pair slides: X velocity (s16, 1/256 px a frame) */
    s16 jitterX; /* ... and Y velocity */
    s16 jitterY; /* bounce off a target: upward speed (8.8) */
    u8 fillerB4[0xB8 - 0xB4];
    u16 jumpInit;
    u8 fillerBA[0xC3 - 0xBA];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 fillerC6[0xC8 - 0xC6];
    u16 unkC8;
    u16 scale;
    u8 cc;
    u8 fillerCD[0xD0 - 0xCD];
};

#endif // GUARD_STRUCT_HERO_BODY_H
