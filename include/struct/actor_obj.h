#ifndef GUARD_STRUCT_ACTOR_OBJ_H
#define GUARD_STRUCT_ACTOR_OBJ_H

#include "global.h"

/* the pair's two ActorData sit next to each other */
struct ActorObj
{
    u8 filler0[0x4 - 0x0];
    struct SpriteNode *node;
    struct ActorPose *pose;
    struct SpriteNode *nodes;
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x22 - 0x1C];
    s16 fxLife;
    u16 unk24;
    u8 filler26[0x28 - 0x26];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child; /* second sprite that moves with this one (child) */
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x47 - 0x44];
    s8 unk47; /* frame box height, set by find_frame_entry */
    u8 filler48[0x4C - 0x48];
    void (*state)(struct ActorObj *);
    void (*savedState)(struct ActorObj *);
    void (*handler54)(struct ActorObj *);
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    void *handler64;
    void (*handler68)(struct ActorObj *);
    s32 unk6C;
    u16 unk70;
    u16 unk72;
    u8 byte74; /* draw group */
    u8 byte75; /* draw depth within the group */
    u8 mode;
    u8 flags77;
    u8 dir;
    u8 flags; /* MOTION_TARGET_ABSOLUTE */
    s16 motionStart; /* start_motion: frames of the move, or 0 to work them out from motionSpeed */
    s16 motionSpeed; /* start_motion: speed when motionStart is 0 */
    s16 progress;
    s32 index; /* time of the move left, 8.8 frames (0: arrived) */
    s32 targetX; /* where start_motion moves the actor (8.8) */
    s32 targetY;
    s32 targetH;
    u8 filler90[0x92 - 0x90];
    s16 unk92; /* height of a jump arc set up by place_targets / set_motion_offsets */
    s32 dhStep; /* gravity: added to dh every frame of a jump or drift */
    s32 ground;
    s32 param9C; /* jump arc (obj_jump_setup / obj_jump_arc_fly): targetH = apex height in px arc: -curvature, height = (t - paramA0 / 2)^2 * param9C + apex */
    s32 paramA0; /* jump arc: flight time in frames */
    s32 paramA4; /* slides: X distance to cover (1/256 px) */
    s32 paramA8; /* slides: Y distance to cover (1/256 px) */
    u16 timer; /* jump arc: frames flown */
    s16 dx; /* hop velocity: X and Y offsets, damped by 0xFD/0x100 per frame */
    s16 dy; /* jump arc: start y in pixels */
    s16 dh; /* hop velocity: height, gained by dhStep (gravity) each frame */
    u8 fillerB4[0xC3 - 0xB4];
    s8 offsetC3; /* offset (pixels) of the point others aim at: X, Y, height */
    s8 offsetC4;
    s8 unkC5;
    u8 fillerC6[0xC8 - 0xC6];
};

#endif // GUARD_STRUCT_ACTOR_OBJ_H
