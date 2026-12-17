/* Gliding actors: flights back to the owner, their child sequence, link timers, and the pair
 * child and arc motions. */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/actor_flags77.h"
#include "actor/actor_motion.h"
#include "actor/glide.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "effect/particle_points.h"
#include "battle/partner_contact.h"

// ActorPose.flags: the current animation has finished.
#define POSE_FLAG_ANIM_DONE 0x08

// ActorObj.flags: targetX/targetY/phase are absolute, not relative to the position
// (read and cleared by start_motion).
#define ACTOR_FLAG_ABS_TARGET 0x20

// Once the pose's animation has finished, starts the glide back to the owner: sets sprite
// action 3, aims at the owner's part (a fixed offset to the right), and hands over to
// glide_obj_index_wait_action4 until the object arrives. Plays sound 0x81.
void obj_active_move_to_owner(struct Actor *obj)
{
    u8 *flags;
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x1800;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        flags = &obj->flags;
        *flags |= ACTOR_FLAG_ABS_TARGET;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))glide_obj_index_wait_action4;
        set_slot_value(0x81, -1);
    }
}

// First step of the actor's child sequence (after glide_obj_index_wait_action4). Once the
// current animation ends it plays sound slot 0x116 and action 5, spawns a 0x40A5 child just below
// it (facing like its pose, bit 6 of unk11), passes paramA4 on as the pose command, and joins the
// object list with obj_link_lookup_action1 as its link handler before obj_respawn_child_6 runs.
void obj_active_spawn_child_5(struct Actor *obj)
{
    struct Actor *child;
    u8 *childFlagsp;
    u8 childFlags;

    if ((obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE) != 0)
    {
        set_slot_value(0x116, -1);
        obj->param9C = 0;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40A5, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100,
                          ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        childFlagsp = &child->flags;
        childFlags = *childFlagsp;
        childFlags |= 1;
        childFlags |= 8;
        *childFlagsp = childFlags;
        obj->sprite->animSpeed = obj->paramA4;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler60 = (void (*))(s32 (*))obj_link_lookup_action1;
        obj->state = (void (*)(struct Actor *))obj_respawn_child_6;
    }
}

// Second step of the actor's child sequence. When param9C reaches 1 (set by obj_timer_next_action)
// it re-joins the object list with obj_link_lookup_action1 as its link handler. Once the current
// animation ends it releases its child, marks phase 0x10 in param9C, plays action 6, spawns a new
// 0x40A5 child just below it (facing like its pose) and moves on to obj_respawn_child_7_move.
void obj_respawn_child_6(struct Actor *obj)
{
    struct Actor *child;
    u8 *childFlagsp;
    u8 childFlags;

    if (obj->param9C == 1)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler60 = (void (*))(s32 (*))obj_link_lookup_action1;
        obj->param9C++;
    }
    if ((obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE) != 0)
    {
        obj_release((struct PoolObj *)obj->child);
        obj->param9C |= 0x10;
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40A5, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100,
                          ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        childFlagsp = &child->flags;
        childFlags = *childFlagsp;
        childFlags |= 1;
        childFlags |= 8;
        *childFlagsp = childFlags;
        obj->state = (void (*)(struct Actor *))obj_respawn_child_7_move;
    }
}

// Third step of the actor's child sequence. When param9C reaches 0x11 it re-joins the object
// list with obj_link_lookup_action1 as its link handler. Once the current animation ends it
// releases its child and leaves the list, plays action 7, spawns a new 0x40A5 child just below
// it (facing like its pose), and glides to 0x30 px right of its owner's part target before
// obj_index_wait_finish_child takes over.
void obj_respawn_child_7_move(struct Actor *obj)
{
    struct Actor *child;
    u8 *childFlagsp;
    u8 childFlags;
    u8 *flagsp;

    if (obj->param9C == 0x11)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler60 = (void (*))(s32 (*))obj_link_lookup_action1;
        obj->param9C++;
    }
    if ((obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE) != 0)
    {
        obj_release((struct PoolObj *)obj->child);
        obj_list_remove((struct SpriteObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->sprite->animSpeed = 0x10;
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40A5, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100,
                          ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        childFlagsp = &child->flags;
        childFlags = *childFlagsp;
        childFlags |= 1;
        childFlags |= 8;
        *childFlagsp = childFlags;
        obj->targetX = (obj->owner)->part->targetX + 0x3000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        flagsp = &obj->flags;
        *flagsp |= ACTOR_FLAG_ABS_TARGET;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_wait_finish_child;
    }
}

/* Spawns object 0x40A4 just above this one and throws it in an arc to the owner's target X: the arc
   lasts one frame per 2 pixels of distance and peaks 0x3000 (48 pixels) above its start. The child
   shares the link and owner, and lands in obj_lift_step_finish. */
void obj_spawn_linked_child(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *walk;
    s32 offsetX;
    s32 rounded;
    s32 frames;
    s32 halfFrames;
    s32 curve;

    child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40A4, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                      obj->baseZ / 0x100 + 0x20, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    /* walks to the end of the child list (the result is unused) */
    walk = obj->child;
    if (walk != NULL)
    {
        do
        {
            walk = walk->child;
        } while (walk != NULL);
    }
    obj_child_flags(obj, child, 0x20);
    child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler60 = (void (*))(s32 (*))obj_lookup_slot_or_finish;
    child->drawGroup = obj->drawGroup;
    child->targetX = (obj->owner)->part->targetX;
    child->dx = child->baseX / 0x100;
    child->dh = child->baseZ / 0x100;
    offsetX = ((s32)child->dx << 8) - child->targetX;
    rounded = offsetX;
    if (offsetX < 0)
    {
        rounded = offsetX + 0x1FF;
    }
    frames = rounded >> 9;
    halfFrames = (frames + (s32)((u32)rounded >> 31)) >> 1;
    curve = 0x3000 / (halfFrames * halfFrames);
    if (curve == 1)
    {
        curve = 2;
    }
    child->param9C = -curve;
    child->paramA0 = frames;
    child->paramA4 = -offsetX;
    child->timer = 0;
    child->state = (void (*)(struct Actor *))obj_lift_step_finish;
}

#define ACTOR_POSE_ANIM_DONE 0x08 /* ActorPose.flags: the current animation has finished */

/* ActorObj.flags: start_motion takes targetX/Y/H as a position instead of an offset from posX/Y/H
   (and clears the flag) */
#define MOTION_TARGET_ABSOLUTE 0x20

/* ActorObj.param9C during the child sequence (obj_respawn_child_6, obj_respawn_child_7_move):
   bits 4-7 the step, bits 0-3 how often the step has been restarted after its link was lost */
#define CHILD_SEQ_STEP_MASK 0xF0
#define CHILD_SEQ_RETRY_MASK 0x0F
#define CHILD_SEQ_STEP_SPAWN 0x00 /* obj_respawn_child_6 */
#define CHILD_SEQ_STEP_MOVE 0x10  /* obj_respawn_child_7_move */


/* After the actor lost its link in the child sequence (obj_link_lookup_action1 waits 8 frames):
 * the first time in a step it restarts that step (action 5 for obj_respawn_child_6, action 6 for
 * obj_respawn_child_7_move) and counts the retry in param9C; a second loss, or a later step, gives
 * up with action 0xC and waits in wait_for_index. */
void obj_timer_next_action(struct Actor *obj)
{
    s32 step;

    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        step = obj->param9C & CHILD_SEQ_STEP_MASK;
        switch (step)
        {
        case CHILD_SEQ_STEP_SPAWN:
            if ((obj->param9C & CHILD_SEQ_RETRY_MASK) == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
                obj->param9C++;
                obj->state = (void (*)(struct Actor *))obj_respawn_child_6;
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
                obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
            }
            break;
        case CHILD_SEQ_STEP_MOVE:
            if ((obj->param9C & CHILD_SEQ_RETRY_MASK) == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
                obj->param9C++;
                obj->state = (void (*)(struct Actor *))obj_respawn_child_7_move;
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
                obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
            }
            break;
        default:
            sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
            obj->sprite->animSpeed = 0x10;
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
            break;
        }
    }
}

/* One frame of the arc obj_spawn_linked_child throws an object in: X moves evenly from dx over
 * paramA4 in paramA0 frames, the height follows a parabola (param9C < 0) peaking 0x3000 above dh
 * halfway through. Once it is down to 8 pixels, spawns effect 0x113D where it is and releases it. */
void obj_lift_step_finish(struct Actor *obj)
{
    s32 fromPeak;

    obj->posX = obj->paramA4 * (s16)obj->timer / obj->paramA0 + ((s32)obj->dx << 8);
    fromPeak = (s16)obj->timer - obj->paramA0 / 2;
    obj->posZ = (fromPeak * fromPeak) * obj->param9C + 0x3000 + ((s32)obj->dh << 8);
    obj->timer++;
    if (obj->posZ <= 0x800)
    {
        effect_spawn_at(0x113D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the pose's animation is done, starts the actor's move to the right of its owner's part (0x3000 along X,
 * same Y, at its base height) with action 0xD, sets the move speed and the slot 0x81 value, and waits in
 * obj_index_wait_slot_then_state until the move has arrived. */
void obj_active_move_to_owner_action_d(struct Actor *obj)
{
    u8 *flags;
    if (obj->sprite->flags.byte & ACTOR_POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x3000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        flags = &obj->flags;
        *flags |= MOTION_TARGET_ABSOLUTE;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_wait_slot_then_state;
        set_slot_value(0x81, -1);
    }
}

/* Once the actor has arrived (index 0), starts action 0xE, waits paramA8 frames in obj_timer_action_a_slot,
 * stops song 0x81 and clears slot 0xAF. */
void obj_index_wait_slot_then_state(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        obj->timer = obj->paramA8;
        obj->state = (void (*)(struct Actor *))obj_timer_action_a_slot;
        sound_stop_song(0x81);
        set_slot_value(0xAF, -1);
    }
}

/* Looks up the object's slot. If there is none, spawns the effect 0x113D at its base point, releases
 * the object and returns 0. Otherwise returns the slot status unchanged. */
u32 obj_lookup_slot_or_finish(struct Actor *obj)
{
    u32 status = lookup_slot(obj);
    if (status != 0)
    {
        return status;
    }
    effect_spawn_at(0x113D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
    return 0;
}

// Looks up the object's link slot. If one is found, returns it unchanged. Otherwise releases
// the child, switches to sprite action 1 and waits 8 frames in obj_timer_next_action; returns 0.
u32 obj_link_lookup_action1(struct Actor *obj)
{
    u32 result = lookup_link_slot(obj);
    if (result != 0)
    {
        return result;
    }
    if (obj->child != NULL)
    {
        obj_release((struct PoolObj *)obj->child);
    }
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = (void (*)(struct Actor *))obj_timer_next_action;
    return 0;
}

/* State for the index-0 object once its child is done: releases the child, then waits 3 ticks
 * before moving on to glide_obj_timer_action8. Other objects do nothing here. */
void obj_index_wait_finish_child(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_release((struct PoolObj *)obj->child);
        obj->timer = 3;
        obj->state = (void (*)(struct Actor *))glide_obj_timer_action8;
    }
}

/* For the first object of the group (index 0): plays sprite action 4, moves on to
 * obj_active_spawn_child_5 and stops song 0x81. Other objects do nothing. */
void glide_obj_index_wait_action4(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_active_spawn_child_5;
        sound_stop_song(0x81);
    }
}

/* Gives the object a side counter of 2 when it has none, copies it to paramA8, and moves on to
 * glide_obj_wait_ready_action2_b. Always returns 1. */
s32 obj_init_side_counter(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 2;
    }
    obj->paramA8 = obj->param9C;
    obj->state = (void (*)(struct Actor *))glide_obj_wait_ready_action2_b;
    return 1;
}

/* Sets up the motion parameters of an actor: when param9C is still 0 it gets the default mode 3 and an
   arc length of 0x20 frames (paramA0). paramA4 and paramA8 take those values, then the actor moves on
   to obj_action2_cmd10. */
s32 obj_init_motion_params(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 3;
        obj->paramA0 = 0x20;
    }
    obj->paramA4 = obj->paramA0;
    obj->paramA8 = obj->param9C;
    obj->state = (void (*)(struct Actor *))obj_action2_cmd10;
    return 1;
}

/* Timer state of an actor that waits for its pose animation to finish. Each frame the
 * animation is done, the timer counts down and plays sound 0xAF. When it runs out, the actor
 * switches to action 0xA, rearms the timer from paramA8 and moves to obj_active_timer_action_b,
 * which plays sound 0xD5 while it waits. */
void obj_timer_action_a_slot(struct Actor *obj)
{
    if (obj->sprite->flags.byte & ACTOR_POSE_ANIM_DONE)
    {
        obj->timer--;
        if ((s16)obj->timer > 0)
        {
            set_slot_value(0xAF, -1);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
            obj->timer = obj->paramA8 - 1;
            obj->state = (void (*)(struct Actor *))obj_active_timer_action_b;
            set_slot_value(0xD5, -1);
        }
    }
}

/* State of a gliding object: waits while is_state_busy() is set. Once free, it switches the sprite
 * to action 2 and moves on to obj_active_move_to_owner_action_d. */
void glide_obj_wait_ready_action2_b(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_active_move_to_owner_action_d;
    }
}

/* While the pose's animation has finished (ACTOR_POSE_ANIM_DONE), counts the timer down; when it
 * runs out, starts action 8, reloads the timer from paramA8 and goes on to obj_active_spawn_part_sprite. */
void glide_obj_timer_action8(struct Actor *obj)
{
    if (obj->sprite->flags.byte & ACTOR_POSE_ANIM_DONE)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            obj->timer = obj->paramA8;
            obj->state = (void (*)(struct Actor *))obj_active_spawn_part_sprite;
        }
    }
}

/* Puts the sprite into action 2, sets the pose's cmd20 to 0x10, and moves the object on to obj_active_move_to_owner. */
void obj_action2_cmd10(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->sprite->animSpeed = 0x10;
    obj->state = (void (*)(struct Actor *))obj_active_move_to_owner;
}

/* Second timer state, after obj_timer_action_a_slot: once the pose animation is done, the timer counts
   down while sound 0xD5 is kept playing (slot 0xD5 set to -1). When it runs out, the actor switches to
   action 0xB, goes back to the default object list and moves on to obj_motion_to_owner_800. */
void obj_active_timer_action_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & ACTOR_POSE_ANIM_DONE)
    {
        obj->timer--;
        if ((s16)obj->timer > 0)
        {
            set_slot_value(0xD5, -1);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            obj_list_push_default((struct SpriteObj *)obj);
            obj->state = (void (*)(struct Actor *))obj_motion_to_owner_800;
        }
    }
}

/* Once the pose reports its part as reached (flag 8): switches to action 9, spawns effect 0x112B at the
 * actor's base position, spawns its linked child, plays sound 0x9C and moves on to obj_timer_dispatch_10_11. */
void obj_active_spawn_part_sprite(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        effect_spawn_at(0x112B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_spawn_linked_child(obj);
        set_slot_value(0x9C, -1);
        obj->state = (void (*)(struct Actor *))obj_timer_dispatch_10_11;
    }
}

/* Moves the actor to the point 8 pixels (0x800 in 8.8) right of its owner's part, at the actor's
   base height, at speed 0x200, then waits for it to arrive (obj_init_timer_14). */
void obj_motion_to_owner_800(struct Actor *obj)
{
    u8 *flags;

    obj->targetX = (obj->owner)->part->targetX + 0x800;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = obj->baseZ;
    flags = &obj->flags;
    *flags |= MOTION_TARGET_ABSOLUTE;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = (void (*)(struct Actor *))obj_init_timer_14;
}

/* Once the pose reports its part as reached (flag 8), counts the timer down. While it is still above 0
 * the actor plays action 0x10, sets param9C to 4 and moves on to obj_counter_action8; at 0 it plays
 * action 0x11 and waits in obj_active_wait_state. */
void obj_timer_dispatch_10_11(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer > 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
            obj->param9C = 4;
            obj->state = (void (*)(struct Actor *))obj_counter_action8;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x11, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_active_wait_state;
        }
    }
}

/* After a move to the owner's side (obj_motion_to_owner_800), the actor that is first in its index
 * slot waits 0x14 frames, then goes to obj_timer_remove_action_f. Other actors do nothing. */
void obj_init_timer_14(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x14;
        obj->state = (void (*)(struct Actor *))obj_timer_remove_action_f;
    }
}

/* While the object's pose has flag 8 set, the object goes on in obj_no_child_action_c. */
void obj_active_wait_state(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->state = (void (*)(struct Actor *))obj_no_child_action_c;
    }
}

/* Once the pose reports its part as reached (flag 8), counts param9C down (set to 4 by
 * obj_timer_dispatch_10_11). At 0 it plays action 8 and moves on to obj_active_spawn_part_sprite. */
void obj_counter_action8(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->param9C--;
        if (obj->param9C <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_active_spawn_part_sprite;
        }
    }
}

/* Counts the object's timer down one frame; when it runs out, takes the object off its list, switches
   the sprite to action 0xF and waits for its index to come up. */
void obj_timer_remove_action_f(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        obj_list_remove((struct SpriteObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Counts the objects in obj's child chain. With no children, plays action 0xC on obj and waits for the next index. */
void obj_no_child_action_c(struct Actor *obj)
{
    u8 childCount = 0;
    struct Actor *child = obj->child;
    if (child != NULL)
    {
        do
        {
            childCount++;
            child = child->child;
        } while (child != NULL);
    }
    if (childCount == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Once the actor's animation has finished: it plays action 3 (4 when param9C is set) and moves at
   speed 0x14C to 0x40 px right of its owner's part's target, at Y 0x68 px and its own base height,
   with move sound 0x129 (0x12A when paramA0 is set), which obj_wait_slots_action stops when it
   arrives. */
void obj_active_motion_14c(struct Actor *obj)
{
    u8 *flags;

    if (obj->sprite->flags.byte & ACTOR_POSE_ANIM_DONE)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        }
        obj->targetX = (obj->owner)->part->targetX + 0x4000;
        obj->targetY = 0x6800;
        obj->targetZ = obj->baseZ;
        flags = &obj->flags;
        *flags |= MOTION_TARGET_ABSOLUTE;
        obj->motionSpeed = 0x14C;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_wait_slots_action;
        if (obj->paramA0 == 0)
        {
            set_slot_value(0x129, -1);
        }
        else
        {
            set_slot_value(0x12A, -1);
        }
    }
}

/* The sprite node an object draws with (sprite_node_take). */
struct ActorNode
{
    struct ActorNode *next;
    struct Sprite *pose;
    void **link;
};

/* ActorObj.dir (+0x78) as bits. */
struct ActorFlags78
{
    u8 low5 : 5;
    u8 kind : 3;
};


/* Spawns the trailing pair for an object whose pose has flag 8: a child (sprite 0x4092, or 0x4093
 * when param9C is set) that is linked into the owner's chain, and a tail (0x4094) that follows the
 * child through a chain of five sprite nodes. The object then hands over to obj_owner_slot_action. */
void obj_spawn_pair_child(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *tail;
    struct ActorNode *node;
    void **chainLink;
    void **nextLink;
    s32 i;

    if (!(obj->sprite->flags.byte & 8))
        return;
    if (obj->param9C == 0)
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
    else
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
    if (obj->param9C == 0)
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4092, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x13, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    else
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4093, obj->baseX / 0x100 - 0xF, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x13, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    if (obj->paramA0 == 1)
        obj->child->child = child;
    else
        obj->child = child;
    ((struct ActorFlags78 *)&child->flags78)->kind = 1;
    ((struct ActorFlags77 *)child)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
    ((struct ActorFlags77 *)child)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    child->handler68 = (void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler5C = (s32 (*)(struct Actor *, s32, s32))obj_query_contact_action1;
    child->drawGroup = obj->drawGroup;
    child->state = obj_motion_init_600;

    tail = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4094, obj->baseX / 0x100 - 9, obj->baseY / 0x100 + 2,
                     obj->baseZ / 0x100 + 0x10, ((u32)obj->sprite->mirror << 25) >> 31, 1);
    child->child = tail;
    ((struct ActorFlags78 *)&tail->flags78)->kind = 0;
    ((struct ActorFlags77 *)tail)->bit6_2 = ((struct ActorFlags77 *)obj)->bit6_2;
    ((struct ActorFlags77 *)tail)->bit5_2 = ((struct ActorFlags77 *)obj)->bit5_2;
    tail->handler68 = (void (*)(struct Actor *))on_arrive;
    tail->anim = (const u8 *)(s32)obj->anim;
    tail->owner = child;
    tail->drawGroup = obj->drawGroup;
    tail->state = obj_fan_out_children;
    chainLink = (void **)&tail->nodes;
    node = (struct ActorNode *)sprite_node_take();
    tail->node = (struct SpriteNode *)node;
    node->pose = tail->sprite;
    node->link = chainLink;
    for (i = 0; i < 5; i++)
    {
        nextLink = (void **)sprite_node_alloc(tail->posX, tail->posY, tail->posZ);
        *chainLink = nextLink;
        chainLink = nextLink;
    }
    *chainLink = 0;
    tail->dx = tail->baseX / 0x100;
    tail->dy = tail->baseY / 0x100;
    tail->dh = tail->baseZ / 0x100;
    tail->targetX = child->baseX;
    tail->targetY = child->baseY;
    tail->targetZ = child->baseZ;
    obj->state = obj_owner_slot_action;
    if (obj->paramA0 == 0)
        set_slot_value(0x12B, -1);
    else
        set_slot_value(0x12B, -1);
}

/* Remembers the start point (dx, dy, dh, in px) and moves obj at speed 0x600 to its owner's part,
 * 2 units further in Y and 16 px (0x1000, 24.8) higher, as an absolute target. The child is put on
 * obj, and obj_track_child_timer keeps it there until obj arrives. */
void obj_motion_init_600(struct Actor *obj)
{
    u8 *flags;

    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseZ / 0x100;
    obj->targetX = obj->owner->part->targetX;
    obj->targetY = obj->owner->part->targetY + 2;
    obj->targetZ = obj->owner->part->targetH + 0x1000;
    flags = &obj->flags;
    *flags |= ACTOR_FLAG_ABS_TARGET;
    obj->motionSpeed = 0x600;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    obj->state = obj_track_child_timer;
}

/* Keeps the child on obj while the timer runs down. When it expires, hands obj's link to the
 * part's object (with on_arrive as its arrival handler). If the part's unkF6 is 0, that object
 * stops and obj and its child are released; otherwise obj moves back to its start point
 * (dx, dy, dh) at speed 0x600 and obj_track_child_then_finish releases them on arrival. */
void obj_child_timer_finish(struct Actor *obj)
{
    struct Actor *partObj;
    u8 *flags;

    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        partObj = (struct Actor *)((u8 *)obj->part + 8);
        partObj->handler68 = (void (*)(struct Actor *))on_arrive;
        partObj->anim = (const u8 *)(s32)obj->anim;
        obj->anim = 0;
        if (partObj->part->hp == 0)
        {
            obj_stop((struct Actor *)partObj);
            obj_release((struct PoolObj *)obj->child);
            obj_release((struct PoolObj *)obj);
        }
        else
        {
            obj->targetX = obj->dx << 8;
            obj->targetY = obj->dy << 8;
            obj->targetZ = obj->dh << 8;
            flags = &obj->flags;
            *flags |= ACTOR_FLAG_ABS_TARGET;
            obj->motionSpeed = 0x600;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            obj->state = obj_track_child_then_finish;
        }
    }
}

/* Spreads the chain of objects linked through chainNext (this object first) evenly along the line
 * from the start point (dx, dy, dh, in pixels) towards the target point 16 px right of
 * (targetX, targetY, targetH): the n-th link is put n/6 of the way there. The target is also
 * turned into screen coordinates (offset_three_words_camera), but that result goes unused. */
void obj_fan_out_children(struct Actor *obj)
{
    s32 endX;
    s32 endY;
    s32 endH;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 spanX;
    s32 spanY;
    s32 spanH;
    s32 sumX;
    s32 sumY;
    s32 sumH;
    s32 *link;
    s32 t;

    endX = obj->targetX + 0x1000;
    endY = obj->targetY;
    endH = obj->targetZ;
    t = endX;
    if (endX < 0)
    {
        t = obj->targetX + 0x10FF;
    }
    screenX = t >> 8;
    t = endY;
    if (endY < 0)
    {
        t += 0xFF;
    }
    screenY = t >> 8;
    t = endH;
    if (endH < 0)
    {
        t += 0xFF;
    }
    screenH = t >> 8;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);

    startX = obj->dx << 8;
    startY = obj->dy << 8;
    startH = obj->dh << 8;
    spanX = endX - startX;
    spanY = endY - startY;
    spanH = endH - startH;

    /* link[0] is chainNext, link[1-3] the link's posX, posY, posH */
    link = (s32 *)&obj->nodes;
    if (link != NULL)
    {
        sumH = spanH;
        sumY = spanY;
        sumX = spanX;
        do
        {
            s32 x = sumX / 6 + startX;
            s32 y = sumY / 6 + startY;
            s32 h = sumH / 6 + startH;
            link[1] = x;
            link[2] = y;
            link[3] = h;
            link = (s32 *)*link;
            sumH += spanH;
            sumY += spanY;
            sumX += spanX;
        } while (link != NULL);
    }
}

/* Contact handler for kind 3: if query_contact refuses, pass its result on. Otherwise resolve the contact
 * on owner, play action 1, and start the 8-tick timer that ends in obj_child_timer_finish. */
s32 obj_query_contact_action1(struct Actor *obj, struct Actor *owner, s32 kind)
{
    s32 result = query_contact(obj, owner, kind);
    if (result != 0)
    {
        return result;
    }
    resolve_contact_action((struct PartnerObj *)owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                           owner->part->slot != -1 ? 0x13 : 0x12);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = obj_child_timer_finish;
    return 0;
}

/* Stores the object's movement target position: x, y and height. */
void obj_set_target_xyh(struct Actor *obj, s32 x, s32 y, s32 h)
{
    obj->targetX = x;
    obj->targetY = y;
    obj->targetZ = h;
}

/* Moves the child object to this object's position each frame; once the index reaches 0, releases both the child and this object. */
void obj_track_child_then_finish(struct Actor *obj)
{
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj_release((struct PoolObj *)obj->child);
        obj_release((struct PoolObj *)obj);
    }
}

/* Keeps obj's child on obj while obj moves. Once obj's index is 0 (it has arrived), starts the 0x1E-tick
 * timer that ends in obj_child_timer_finish. */
void obj_track_child_timer(struct Actor *obj)
{
    obj_set_target_xyh(obj->child, obj->posX, obj->posY, obj->posZ);
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = obj_child_timer_finish;
    }
}

/* Looks for the object's child in its slot: the grandchild when paramA0 is 1, else the child. Once that is
 * gone, frees slot 0x114 and plays action 8 (variant 0) or 0xC, then moves on to obj_active_motion_14c_b. */
void obj_owner_slot_action(struct Actor *obj)
{
    struct Actor *target;

    if (obj->paramA0 == 1)
    {
        target = obj->child->child;
    }
    else
    {
        target = obj->child;
    }
    if (target == NULL)
    {
        set_slot_value(0x114, -1);
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        }
        obj->state = obj_active_motion_14c_b;
    }
}

/* Action for the object at index 0 (the one that waits on the slots): picks song 0x129 or 0x12A and sprite
 * action 5 or 9 by paramA0 and param9C, sets the slot value for paramA0 to -1, then moves the object on to
 * obj_active_action_6_or_a. Other objects are left alone. */
void obj_wait_slots_action(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->paramA0 == 0)
        {
            sound_stop_song(0x129);
        }
        else
        {
            sound_stop_song(0x12A);
        }
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        }
        obj->state = obj_active_action_6_or_a;
        if (obj->paramA0 == 0)
        {
            set_slot_value(0x123, -1);
        }
        else
        {
            set_slot_value(0x124, -1);
        }
    }
}

/* Sets paramA0 to 1, records in param9C whether the owner's part has a slot (slot != -1), and moves
   the object to obj_idle_check_motion. */
s32 obj_check_owner_slot_a0_1(struct Actor *obj)
{
    obj->paramA0 = 1;
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_idle_check_motion;
    return 1;
}

/* Idle start for an object that follows its owner's part: paramA0 is cleared, and param9C is 0 when
   the owner's part has no slot (slot -1) and 1 when it has one. Then the object moves to
   obj_idle_check_motion. Returns 1. */
s32 obj_check_owner_slot_a0_0(struct Actor *obj)
{
    obj->paramA0 = 0;
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_idle_check_motion;
    return 1;
}

/* Sets the object's hook (handler54) to obj_spawn_effect_child, which runs on the next step and
   spawns the linked effect child. */
void part_hook_next(struct Actor *obj)
{
    obj->handler54 = obj_spawn_effect_child;
}

/* Once the actor's pose has flag 8 set, it switches to sprite action 0xD and starts a motion at
   speed 0x14C to its base point (dx, dy in pixels, target height baseH; flags 0x20 set), then
   waits idle. */
void obj_active_motion_14c_b(struct Actor *obj)
{
    u8 *flags;
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->targetX = obj->dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetZ = obj->baseZ;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x14C;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = obj_index_wait_idle_action0;
    }
}

/* While the object's pose has flag 8, plays action 6 (or action 0xA when param9C is set, the other side)
   and moves the object on to obj_spawn_pair_child. */
void obj_active_action_6_or_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        }
        obj->state = obj_spawn_pair_child;
    }
}

/* Once no state is busy, starts the idle action (2) and sets the motion speed dx and dy to the
 * base position in whole pixels. If paramA0 is set, param9C flips between 0 and 1 on each start. */
void obj_idle_check_motion(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        if (obj->paramA0 != 0)
        {
            obj->param9C = (obj->param9C + 1) & 1;
        }
        obj->state = obj_active_motion_14c;
    }
}

/* Spawns the linked child 0x4095 of obj, sets bits 0 and 3 of its flags and gives it obj's byte75 minus 2,
   then sets obj's sprite action to 0 and clears its state. */
void obj_spawn_effect_child(struct Actor *obj)
{
    struct Actor *child = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4095, (struct PoolObj *)0);
    u8 *childFlags;
    s32 flags;
    s32 count;
    childFlags = &child->flags;
    flags = *childFlags;
    flags |= 1;
    flags |= 8;
    *childFlags = flags;
    count = obj->drawDepth;
    child->drawDepth = count - 2;
    sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    obj->state = 0;
}

/* Chain step: when the object's index is 0, plays animation action 0 and moves to wait_for_index. */
void obj_index_wait_idle_action0(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))wait_for_index;
    }
}
