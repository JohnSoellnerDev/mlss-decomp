#ifndef GUARD_STRUCT_ACTOR_H
#define GUARD_STRUCT_ACTOR_H

#include "global.h"
#include "struct/actor_flags77_byte.h"

/* A battle object (0xD0 bytes): positions are 8.8 fixed point, Z is the height. */
struct Actor
{
    struct Actor *next; /* next entry when listed in World.nodes */
    struct DrawNode *node; /* its entry in the draw list; actors placed by place_part_sprite keep their routine here */
    struct Sprite *sprite;
    struct SpriteNode *nodes; /* list of extra sprite parts (each node starts with its next pointer) */
    s32 posX;
    s32 posY;
    s32 posZ; /* drawn height: baseZ + dh while an arc runs */
    s16 rate;
    u16 unk1E;
    s16 subTimer;
    s16 fxLife;
    u16 count;
    u16 timer2;
    struct ActorPart *part;
    struct Actor *owner;
    struct Actor *child;
    struct HeroNode *heroNode;
    s32 baseX;
    s32 baseY;
    s32 baseZ; /* height the current jump arc started from */
    u8 unk44;
    u8 unk45;
    u8 unk46;
    s8 unk47;
    u8 unk48;
    u8 unk49;
    u8 filler4A[0x4C - 0x4A];
    void (*state)(struct Actor *);
    void (*savedState)(struct Actor *);
    void *handler54;
    void *handler58;
    void *handler5C;
    void *handler60;
    void *handler64;
    void (*handler68)(struct Actor *);
    const u8 *anim;
    u16 unk70;
    u16 unk72;
    u8 drawGroup;
    u8 drawDepth; /* within the group */
    u8 mode;
    union ActorFlags77Byte flags77;
    u8 flags78;
    u8 flags;
    s16 motionStart; /* start_motion: frames of the move, or 0 to work them out from motionSpeed */
    s16 motionSpeed; /* start_motion: speed when motionStart is 0 */
    s16 progress; /* how much of motionLeft one frame of motion_step covers */
    s32 motionLeft; /* time of the move left, 8.8 frames (0: arrived) */
    s32 targetX; /* where start_motion moves the actor */
    s32 targetY;
    s32 targetZ;
    u8 filler90[0x92 - 0x90];
    s16 arcHeight; /* height of a jump arc set up by place_targets / set_motion_offsets */
    s32 dhStep; /* vertical velocity, added to dh every step */
    s32 ground;
    s32 param9C; /* arc flight: height curve (negative); else a mode / spin value */
    s32 paramA0; /* arc flight: its length in frames */
    s32 paramA4; /* arc flight: x distance to the target (8.8) */
    s32 paramA8; /* arc flight: y distance to the target (8.8) */
    u16 timer; /* frames in the current state (arc flight: frames flown) */
    s16 dx; /* arc flight: start x, y, z in whole units */
    s16 dy;
    s16 dh; /* height offset above baseZ; negative once the arc is falling */
    u8 fillerB4[0xB8 - 0xB4];
    u16 jumpInit;
    u8 fillerBA[0xC3 - 0xBA];
    s8 ofsX; /* offset (pixels) of the point others aim at */
    s8 ofsY;
    s8 ofsZ;
    u8 fillerC6[0xC8 - 0xC6];
    u16 unkC8;
    u16 scale;
    u8 cc;
    u8 fillerCD[0xD0 - 0xCD];
};

#endif // GUARD_STRUCT_ACTOR_H
