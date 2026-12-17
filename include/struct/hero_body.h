#ifndef GUARD_STRUCT_HERO_BODY_H
#define GUARD_STRUCT_HERO_BODY_H

#include "global.h"

/* A hero's body object (body_set_pose): position in 1/256 pixels, and its hero data, whose byte
 *    at 0xF4 is the unit of its sprite in gWorld->partsByUnit. */
struct HeroBody
{
    struct HeroBody *next; /* next entry when listed in World.nodes */
    struct ChildList *list;
    struct Sprite *sprite;
    struct ChildNode *nodes; /* list of extra sprite parts (each node starts with its next pointer) */
    s32 posX;
    s32 posY;
    s32 posZ;
    s16 rate;
    s16 side;
    s16 subTimer;
    u8 filler22[0x24 - 0x22];
    u16 count;
    u16 timer2;
    struct ActorPart *part;
    struct HeroBody *owner; /* for the heroes: the partner */
    struct HeroBody *child;
    struct HeroNode *heroNode;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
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
    u8 drawGroup;
    u8 drawDepth;
    u8 mode; /* bits 1-2: 1 or 2 while the hero can still act (not knocked out) */
    u8 flags77;
    u8 flags78;
    u8 flags; /* bit 5: the current move (or progress) has finished */
    s16 motionStart; /* added to progress each frame (scaled by motionSpeed / 0x100) */
    s16 motionSpeed; /* 0x100 full speed, 0x4C slow */
    s16 progress; /* 0..0x3FFF, advanced by state_stack_advance_progress */
    u8 filler80[0x84 - 0x80];
    s32 targetX; /* where start_motion moves the actor (the hero states: see struct HeroWork) */
    s32 targetY;
    s32 targetZ;
    u8 filler90[0x92 - 0x90];
    s16 arcHeight;
    s32 dhStep; /* how fast the jump arc is crossed (set by set_motion_offsets) */
    s32 ground; /* the arc peaks at progress arcPeak * 0x4000 / dhStep */
    s32 param9C; /* hero A in the pair slides: frames left before it ends */
    s32 paramA0; /* ... and the cursor art shown over hero B while it aims (0: none) */
    s32 paramA4; /* partner roulette: cursor lit over a slot */
    s32 paramA8; /* partner roulette: 8.8 frames until the cursor blinks */
    u16 timer; /* frames in the current state (the hero states: see struct HeroWork) */
    s16 dx; /* hero A in the pair slides: X velocity (s16, 1/256 px a frame); the hero states: see struct HeroWork */
    s16 dy; /* ... and Y velocity */
    s16 dh; /* bounce off a target: upward speed (8.8) */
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
