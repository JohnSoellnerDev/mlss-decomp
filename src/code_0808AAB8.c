#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 cmd;
    u8 unk21;
};

/* ActorPose.flags; bit 3 (8) is set when the animation has reached its end */
struct PoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2; /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 high : 5;
};

/* ActorPose.flags: the animation has reached its end */
#define POSE_ANIM_DONE 8

/* ActorPose.unk11 */
struct PoseFacingBits
{
    u8 low6 : 6;
    u8 mirrored : 1; /* facing the other way */
    u8 high : 1;
};

struct Flags79Bits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 top3 : 3;
};

struct ActorPart
{
    u8 filler0[0x40];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler1[0xB4 - 0x4C];
    u16 unkB4;
    u8 filler2[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler3[0xEC - 0xE4];
    s16 slot;
    u8 filler4[0xF6 - 0xEE];
    s16 timerF6;
};

struct ActorObj
{
    u8 filler0[0x08];
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    void (*savedState)(struct ActorObj *);
    u8 filler54[0x58 - 0x54];
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 counter;
    u8 filler76[0x77 - 0x76];
    u8 flags77;
    u8 flags78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 acc94;
    s32 unk98;
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void set_slot_value(u32 id, s32 value);
void set_cur_flags_both(s32 flags);
void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_release(struct ActorObj *obj);
void obj_list_remove(struct ActorObj *obj);
void obj_list_push_arg(struct ActorObj *obj, u32 arg);
void start_motion(struct ActorObj *obj);
void await_child_pose(struct ActorObj *obj);
void turn_and_arrive(struct ActorObj *obj);
void wait_for_index(struct ActorObj *obj);
void remove_if_no_index(struct ActorObj *obj);
void pose_update_if_visible_f(struct ActorObj *obj);
void pose_update_if_visible_g(struct ActorObj *obj);

/* Once the current animation has finished: sets owner-state flag 0x40000000 (both copies), plays
 * action 6 (looping) and sound 0x9D, and spawns object 0x405A at the actor's position, facing the
 * same way, as its child. The child plays action 0 and holds its last frame, with tag 0xFF;
 * await_child_pose then waits for it. */
void spawn_child_405a(struct ActorObj *obj)
{
    s32 clearMask;
    struct ActorPart *part;

    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        set_cur_flags_both(0x40000000);
        sprite_set_action(obj, 6, 0, 0);
        set_slot_value(0x9D, -1);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
        clearMask = ~6;
        part = obj->part;
        /* bit 6 of pose->unk11: facing (mirrored) */
        obj->child = obj_spawn(part, 0x405A, obj->posX / 0x100, obj->posY / 0x100, obj->posH / 0x100,
                               ((u32)obj->pose->unk11 << 25) >> 31, 1);
        sprite_set_action(obj->child, 0, 0, 0);
        /* mode 1: hold the last frame */
        obj->child->pose->flags = (obj->child->pose->flags & clearMask) | 2;
        obj->child->tag = 0xFF;
        obj->state = await_child_pose;
    }
}

/* Once the current animation has finished: releases the child, plays sound 0x6C and moves (speed 0x200)
 * to the part's target, playing action 2 (looping) facing the default way; turn_and_arrive follows. */
void finish_child_and_move(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        obj_release(obj->child);
        set_slot_value(0x6C, -1);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, 2, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
        ((struct PoseFacingBits *)&obj->pose->unk11)->mirrored = 0;
        obj->state = turn_and_arrive;
    }
}

/*
 * State: once the pose signals its event (flag 8), switch to action 6, play
 * sound 0x85 (set_slot_value plays a sound) and launch a projectile (sprite
 * 0x4059) from 12 px left / 50 px above this actor. The projectile flies at
 * 3 px per frame to the owner's part target; remove_if_no_index makes it hit
 * and vanish when it arrives.
 */
void spawn_child_4059(struct ActorObj *obj)
{
    struct ActorObj *owner;
    struct ActorObj *shot;
    struct ActorPart *part;

    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 6, 0, 0);
        set_slot_value(0x85, -1);
        obj->state = pose_update_if_visible_g;
        owner = obj->owner;
        part = obj->part;
        shot = obj_spawn(part, 0x4059, obj->posX / 0x100 - 12, obj->posY / 0x100,
                         obj->posH / 0x100 + 50, 1, 1);
        obj->child = shot;
        shot->tag = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->top3 = 1;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->paramA8 = obj->paramA8;
        /* fly to the owner part's target (absolute target, speed 3.0) */
        shot->targetX = owner->part->targetX;
        shot->targetY = owner->part->targetY;
        shot->targetH = owner->part->targetH;
        ((struct Flags79Bits *)&shot->flags79)->bit5 = 1;
        shot->motionSpeed = 0x300;
        shot->motionStart = 0;
        start_motion(shot);
        shot->unk6C = obj->unk6C;
        obj_list_push_arg(shot, 0);
        shot->state = remove_if_no_index;
    }
}

/*
 * State: once the actor's pose sets flag 8, switches it to action 0xA, plays
 * sound slot 0x85 and spawns a type-0x4059 child 12 px left of and 50 px above
 * it. The child copies the actor's params, moves (speed 0x300) to the owner's
 * part target and removes itself once its index is clear.
 */
void spawn_child_4059_b(struct ActorObj *obj)
{
    struct ActorObj *owner;
    struct ActorObj *child;
    struct ActorPart *part;

    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = pose_update_if_visible_f;
        set_slot_value(0x85, -1);
        owner = obj->owner;
        part = obj->part;
        child = obj_spawn(part, 0x4059, obj->posX / 0x100 - 0xC, obj->posY / 0x100,
                          obj->posH / 0x100 + 0x32, 1, 1);
        obj->child = child;
        child->tag = 0xFF;
        ((struct Flags78Bits *)&child->flags78)->top3 = 1;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->targetX = owner->part->targetX;
        child->targetY = owner->part->targetY;
        child->targetH = owner->part->targetH;
        ((struct Flags79Bits *)&child->flags79)->bit5 = 1;
        child->motionSpeed = 0x300;
        child->motionStart = 0;
        start_motion(child);
        child->unk6C = obj->unk6C;
        obj_list_push_arg(child, 0);
        child->state = remove_if_no_index;
    }
}

/* While the object's index is 0, counts its timer down; when it runs out the object leaves
 * the list and starts moving 0x3000 to the right of its base, set to action 2 and state
 * wait_for_index. */
void release_then_move(struct ActorObj *obj)
{
    s32 index = obj->index;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            obj_list_remove(obj);
            obj->targetX = obj->baseX + 0x3000;
            obj->targetY = obj->baseY;
            obj->targetH = obj->baseH;
            ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
            obj->motionSpeed = 0x600;
            obj->motionStart = index;
            start_motion(obj);
            sprite_set_action(obj, 2, 0, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
            obj->state = wait_for_index;
        }
    }
}
