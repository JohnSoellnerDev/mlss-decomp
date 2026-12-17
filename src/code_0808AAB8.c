#include "global.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "struct/flags78_bits.h"
#include "struct/flags79_bits.h"
#include "struct/pose_flag_bits.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/actor_travel.h"
#include "gfx/sprite_objects.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"

/* ActorPose.flags: the animation has reached its end */
#define POSE_ANIM_DONE 8

/* ActorPose.unk11 */
struct PoseFacingBits
{
    u8 low6 : 6;
    u8 mirrored : 1; /* facing the other way */
    u8 high : 1;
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
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        set_slot_value(0x9D, -1);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
        clearMask = ~6;
        part = obj->part;
        /* bit 6 of pose->unk11: facing (mirrored) */
        obj->child = (struct ActorObj *)obj_spawn((struct PoolObj *)part, 0x405A, obj->posX / 0x100, obj->posY / 0x100, obj->posH / 0x100,
                               ((u32)obj->pose->unk11 << 25) >> 31, 1);
        sprite_set_action((struct SpriteObj *)obj->child, 0, 0, 0);
        /* mode 1: hold the last frame */
        obj->child->pose->flags = (obj->child->pose->flags & clearMask) | 2;
        obj->child->byte74 = 0xFF;
        obj->state = (void (*)(struct ActorObj *))await_child_pose;
    }
}

/* Once the current animation has finished: releases the child, plays sound 0x6C and moves (speed 0x200)
 * to the part's target, playing action 2 (looping) facing the default way; turn_and_arrive follows. */
void finish_child_and_move(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        obj_release((struct PoolObj *)obj->child);
        set_slot_value(0x6C, -1);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetH = obj->part->targetH;
        ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
        ((struct PoseFacingBits *)&obj->pose->unk11)->mirrored = 0;
        obj->state = (void (*)(struct ActorObj *))turn_and_arrive;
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
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        set_slot_value(0x85, -1);
        obj->state = (void (*)(struct ActorObj *))pose_update_if_visible_g;
        owner = obj->owner;
        part = obj->part;
        shot = (struct ActorObj *)obj_spawn((struct PoolObj *)part, 0x4059, obj->posX / 0x100 - 12, obj->posY / 0x100,
                         obj->posH / 0x100 + 50, 1, 1);
        obj->child = shot;
        shot->byte74 = 0xFF;
        ((struct Flags78Bits *)&shot->dir)->kind = 1;
        shot->param9C = obj->param9C;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->paramA8 = obj->paramA8;
        /* fly to the owner part's target (absolute target, speed 3.0) */
        shot->targetX = owner->part->targetX;
        shot->targetY = owner->part->targetY;
        shot->targetH = owner->part->targetH;
        ((struct Flags79Bits *)&shot->flags)->bit5 = 1;
        shot->motionSpeed = 0x300;
        shot->motionStart = 0;
        start_motion((struct MotionObj *)shot);
        shot->unk6C = obj->unk6C;
        obj_list_push_arg((struct SpriteObj *)shot, 0);
        shot->state = (void (*)(struct ActorObj *))remove_if_no_index;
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
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->state = (void (*)(struct ActorObj *))pose_update_if_visible_f;
        set_slot_value(0x85, -1);
        owner = obj->owner;
        part = obj->part;
        child = (struct ActorObj *)obj_spawn((struct PoolObj *)part, 0x4059, obj->posX / 0x100 - 0xC, obj->posY / 0x100,
                          obj->posH / 0x100 + 0x32, 1, 1);
        obj->child = child;
        child->byte74 = 0xFF;
        ((struct Flags78Bits *)&child->dir)->kind = 1;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->targetX = owner->part->targetX;
        child->targetY = owner->part->targetY;
        child->targetH = owner->part->targetH;
        ((struct Flags79Bits *)&child->flags)->bit5 = 1;
        child->motionSpeed = 0x300;
        child->motionStart = 0;
        start_motion((struct MotionObj *)child);
        child->unk6C = obj->unk6C;
        obj_list_push_arg((struct SpriteObj *)child, 0);
        child->state = (void (*)(struct ActorObj *))remove_if_no_index;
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
            obj_list_remove((struct SpriteObj *)obj);
            obj->targetX = obj->baseX + 0x3000;
            obj->targetY = obj->baseY;
            obj->targetH = obj->baseH;
            ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x600;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            ((struct PoseFlagBits *)&obj->pose->flags)->mode = 0;
            obj->state = (void (*)(struct ActorObj *))wait_for_index;
        }
    }
}
