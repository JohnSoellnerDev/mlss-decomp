/* Actor jump, fall and pose-animation steps for owner-moved objects and timed motions. */

#include "global.h"
#include "struct/actor_flag_bits.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/actor.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/anim_steps.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_inline.h"
#include "battle/partner_contact.h"
#include "script/slot_values.h"
#include "ram_routines.h"

#define POSE_FLAG_ANIM_DONE 0x08 // ActorPose.flags: the current animation has finished

u32 mt19937_next(void);
u32 rand_below(u32 n, u32 r);

static inline void pose_set_mode_2(struct Actor *obj)
{
    obj->sprite->flags.bits.mode = 1;
}

/* Waits on the timer; when it runs out, takes the target point from the owner's part data,
   starts the motion (speed 0x100) and moves on to obj_wait_then_effect. */
void obj_load_target_motion(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_wait_then_effect;
    }
}

/* For the first object of its group (index 0): counts the wait timer down; when it runs out, clears
   unkA8, plays animation 9, spawns effect 0x138A, sets slot 0xAF to -1, makes obj_lookup_part_then_check
   the object's handler, clears the saved state and timer, and moves on to obj_wait_then_state_78c. */
void obj_wait_then_effect(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer < 0)
        {
            obj->paramA8 = index;
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            effect_from_table_obj(obj, 0x138A);
            set_slot_value(0xAF, -1);
            obj->handler5C = (void (*)(struct Actor *))obj_lookup_part_then_check;
            obj->handler54 = (void (*))index;
            obj->timer = index;
            obj->state = (void (*)(struct Actor *))obj_wait_then_state_78c;
        }
    }
}

/* Looks up a and b on the linked object (kept at data + 0x08); when the lookup finds nothing (0), it
 * runs obj_state_if_part_active on that link. Returns the lookup result. */
u32 obj_lookup_part_then_check(struct Actor *obj, struct Actor *a, u32 b)
{
    struct Actor *link = (struct Actor *)((u8 *)obj->part + 0x08);
    u32 found = lookup_part(link, a, b);

    if (found == 0)
    {
        obj_state_if_part_active(link);
    }
    return found;
}

/* Entry step: moves the actor into obj_action2_notify_then_state, which plays action 2 and then hands over to the pose reset. */
u32 obj_to_action2_notify_then_state(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_action2_notify_then_state;
    return 1;
}

/* Switches the object to obj_clear_timer_action2_notify, the state that clears its timer and sends the action 2 notice. */
u32 obj_to_clear_timer_action2_notify(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_clear_timer_action2_notify;
    return 1;
}

/* Sets the next state to obj_clear_timer_action2_notify, or with a 50% chance to obj_action2_notify_then_state, and returns 1. */
u32 obj_random_action2_or_clear(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_clear_timer_action2_notify;
    if (rand_below(2, mt19937_next()) != 0)
    {
        obj->state = (void (*)(struct Actor *))obj_action2_notify_then_state;
    }
    return 1;
}

/* Counts the object's timer down one frame. When it runs out, moves on to obj_action_a_or_b_then_state. */
void obj_wait_then_state_78c(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj->state = (void (*)(struct Actor *))obj_action_a_or_b_then_state;
    }
}

/* Plays action 2, sends slot value 0x38 (-1), sets the pose to hold its last frame (mode 1, see
 * pose_set_mode_2) and moves on to obj_pose_reset_target_motion. */
void obj_action2_notify_then_state(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x38, -1);
    pose_set_mode_2(obj);
    obj->state = (void (*)(struct Actor *))obj_pose_reset_target_motion;
}

/* Clears the object's timer, plays action 2, sets slot 0x38 to -1 (no owner), sets the pose to
   hold its last frame (mode 1), and moves on to obj_pose_reset_target_motion_b. */
void obj_clear_timer_action2_notify(struct Actor *obj)
{
    obj->timer = 0;
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x38, -1);
    pose_set_mode_2(obj);
    obj->state = (void (*)(struct Actor *))obj_pose_reset_target_motion_b;
}

/* If obj's data has its unkF6 flag set (the part is active), moves obj on to obj_state_when_pose_byte_zero. */
void obj_state_if_part_active(struct Actor *obj)
{
    if (obj->part->hp != 0)
    {
        obj->state = (void (*)(struct Actor *))obj_state_when_pose_byte_zero;
    }
}

/* While the pose's flag bit 3 is set: play action 0xA if unkA8 is set, else action 0xB with effect 0x13CA and
 * the part-lookup handler. Then wait 0x18 frames and move on to obj_wait_then_notify_action2. */
void obj_action_a_or_b_then_state(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        s32 flag = obj->paramA8;

        if (flag != 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            effect_from_table_obj(obj, 0x13CA);
            obj->handler5C = (void (*)(struct Actor *))obj_lookup_part_then_check;
            obj->handler54 = (void (*))flag;
        }
        obj->timer = 0x18;
        obj->state = (void (*)(struct Actor *))obj_wait_then_notify_action2;
    }
}

/* When the pose has flag 0x08: detach it, aim the target at the owner's target (X offset by 0x2000), set the motion speed to 0x200, start the motion and wait for index 3. */
void obj_pose_reset_target_motion(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        obj_detach_active(obj->sprite);
        obj->targetX = (obj->owner)->part->targetX + 0x2000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_wait_index_then_anim3;
    }
}

/* If the pose has flag 0x08 set, takes the pose off the active list and moves obj to its owner's
   target (32 px to the right: 0x2000 in 24.8 fixed point), then starts the motion at speed 0x200
   and hands over to obj_wait_index_then_anim3_b. */
void obj_pose_reset_target_motion_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        obj_detach_active(obj->sprite);
        obj->targetX = (obj->owner)->part->targetX + 0x2000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_wait_index_then_anim3_b;
    }
}

/* Counts the object's timer down one frame at a time. When it runs out, plays sound 0x38, switches to sprite
   action 2, sets pose mode 2 and moves on to obj_pose_reset_part_motion. */
void obj_wait_then_notify_action2(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        set_slot_value(0x38, -1);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        pose_set_mode_2(obj);
        obj->state = (void (*)(struct Actor *))obj_pose_reset_part_motion;
    }
}

/* When the pose's busy flag is clear, zeroes the object's timer and moves it to
   obj_wait_then_notify_action2. */
void obj_state_when_pose_byte_zero(struct Actor *obj)
{
    u8 busy = obj->sprite->anim;

    if (busy == 0)
    {
        obj->timer = busy;
        obj->state = (void (*)(struct Actor *))obj_wait_then_notify_action2;
    }
}

/* Once the move has arrived (index 0), starts action 3, puts the object in link mode 2 (pose_set_mode_2)
 * and waits 8 frames in obj_to_load_target_if_active. */
void obj_wait_index_then_anim3(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        pose_set_mode_2(obj);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_to_load_target_if_active;
    }
}

/* Once the object's index is 0, plays action 3, sets pose mode 2, waits 0x20 frames, then moves
   to obj_to_state_aaa0_if_active. */
void obj_wait_index_then_anim3_b(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        pose_set_mode_2(obj);
        obj->timer = 0x20;
        obj->state = (void (*)(struct Actor *))obj_to_state_aaa0_if_active;
    }
}

/* Once the pose's animation is done (flags bit 3), detaches the pose and starts a move of the actor
   to its part's target position at speed 0x400, flags bit 5 set, then waits for that move to finish
   (obj_wait_index_notify_anim3). */
void obj_pose_reset_part_motion(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        obj_detach_active(obj->sprite);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_wait_index_notify_anim3;
    }
}

/* Once obj's pose has finished its animation (pose flag 8), obj moves on to obj_load_target_motion. */
void obj_to_load_target_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        obj->state = (void (*)(struct Actor *))obj_load_target_motion;
    }
}

/* Once the object's pose has finished its animation (pose flag 8), moves on to obj_wait_prepare_action5_then_state. */
void obj_to_state_aaa0_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        obj->state = (void (*)(struct Actor *))obj_wait_prepare_action5_then_state;
    }
}

/* Once the object's index is 0, plays sound 0xAF, starts sprite action 3, sets its pose to mode 2 and moves
 * on to obj_anim5_if_active_then_state. */
void obj_wait_index_notify_anim3(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        set_slot_value(0xAF, -1);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        pose_set_mode_2(obj);
        obj->state = (void (*)(struct Actor *))obj_anim5_if_active_then_state;
    }
}

/* Counts the wait timer down. When it runs out, the actor goes back on the default list, its handlers
 * are set to the part lookups, it plays action 5 in pose mode 2 and moves on to obj_to_state_aba4_if_active. */
void obj_wait_prepare_action5_then_state(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler5C = (void (*)(struct Actor *))obj_lookup_part_then_check;
        obj->handler60 = (void (*)(struct Actor *))obj_lookup_part_b;
        obj->handler64 = (void (*)(struct Actor *))obj_lookup_part_b;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        set_slot_value(0x38, -1);
        pose_set_mode_2(obj);
        obj->state = (void (*)(struct Actor *))obj_to_state_aba4_if_active;
    }
}

/* Once the object's pose is active (flags bit 3), plays action 5, sets the pose to mode 2 and moves on to obj_anim6_pose_update_if_active. */
void obj_anim5_if_active_then_state(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        pose_set_mode_2(obj);
        obj->state = (void (*)(struct Actor *))obj_anim6_pose_update_if_active;
    }
}

/* Looks up `slot` in the linked part at data+0x08. When the lookup returns 0, the linked part's state
   is updated if it is active (obj_state_if_part_active). Returns the lookup's result. */
u32 obj_lookup_part_b(struct Actor *obj, struct Actor *slot)
{
    struct Actor *link = (struct Actor *)((u8 *)obj->part + 0x08);
    u32 result = lookup_link_slot(link, slot);

    if (result == 0)
    {
        obj_state_if_part_active(link);
    }
    return result;
}

/* Once the object's pose is shown (flags bit 3), moves on to obj_wait_action6_then_state. */
void obj_to_state_aba4_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        obj->state = (void (*)(struct Actor *))obj_wait_action6_then_state;
    }
}

/* Once the object's pose animation has finished, switches it to action 6 and runs on_arrive. */
void obj_anim6_pose_update_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        on_arrive(obj);
    }
}

/* Counts the wait timer down; when it runs out, plays sprite action 6 and moves
   on to obj_wait_action7_then_state. */
void obj_wait_action6_then_state(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->timer = 0;
        obj->state = (void (*)(struct Actor *))obj_wait_action7_then_state;
    }
}

/* Counts the timer down; when it runs below zero, plays action 7, sets pose mode 2, clears the timer
 * and goes on to obj_to_state_ac38_if_active. */
void obj_wait_action7_then_state(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        pose_set_mode_2(obj);
        obj->timer = 0;
        obj->state = (void (*)(struct Actor *))obj_to_state_ac38_if_active;
    }
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), moves the object on to
 * obj_wait_action8_notify_effect. Does nothing while the animation is still playing. */
void obj_to_state_ac38_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->state = (void (*)(struct Actor *))obj_wait_action8_notify_effect;
    }
}

/* Counts the object's timer down; when it runs out, plays action 8, clears slot 0x83, sets the
 * pose to mode 2, starts effect 0x1349, switches the handler to obj_lookup_part_b, clears
 * savedState and moves on to obj_clear_timer_to_acbc_if_active. */
void obj_wait_action8_notify_effect(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        set_slot_value(0x83, -1);
        pose_set_mode_2(obj);
        effect_from_table_obj(obj, 0x1349);
        obj->handler60 = (void (*)(struct Actor *))obj_lookup_part_b;
        obj->handler54 = 0;
        obj->state = (void (*)(struct Actor *))obj_clear_timer_to_acbc_if_active;
    }
}

/* While the pose's flag 8 is set, clears the object's timer and moves it to obj_wait_prep_a_action6_then_state. */
void obj_clear_timer_to_acbc_if_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        obj->timer = 0;
        obj->state = (void (*)(struct Actor *))obj_wait_prep_a_action6_then_state;
    }
}

/* Counts down the object's wait timer. When it runs out, takes the object off the active list,
 * switches it to action 6 and hands it to obj_wait_then_notify_action2 with an 8-frame timer. */
void obj_wait_prep_a_action6_then_state(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj_list_remove((struct SpriteObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_wait_then_notify_action2;
    }
}

struct ActorDirBits
{
    u8 low5 : 5;
    u8 kind : 3;
};

// Once the pose's animation has finished (flags bit 3), throws child object 0x4138 from
// the object's hand at its owner's target: the child gets a jump velocity aimed at that
// point (0x0A units in front, 4 below) and falls until it lands (anim_steps_obj_fall_step).
// The object plays action 3 and sound 0x117, then waits in obj_pose_update_if_active_c.
void obj_spawn_child_part(struct Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 0xA;
    struct Actor *child;
    struct ActorPart *target;

    if (obj->sprite->flags.byte & 0x08)
    {
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4138, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 - 1,
                          obj->baseZ / 0x100 + 0x14, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        ((struct ActorDirBits *)&child->flags78)->kind = 1;
        copy_flags77_bits(obj, child);
        child->state = (void (*)(struct Actor *))anim_steps_obj_fall_step;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler60 = (void (*)(struct Actor *))obj_start_move_if_zero_b;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->drawGroup = 0xFF;
        sprite_set_action((struct SpriteObj *)child, 0, 0, 0);

        // The child lands at the height of the owner's target and flies there.
        child->ground = (obj->owner)->part->targetH;
        target = (obj->owner)->part;
        child->dhStep = jump_velocity(&child->dx, &child->dy, &child->dh,
                                      target->targetX - (child->baseX - aimXOfs),
                                      target->targetY - child->baseY,
                                      child->ground - (child->baseZ - aimHOfs),
                                      0x5C00, 0x466, 0x100, 0);
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        pose_set_mode_2(obj);
        set_slot_value(0x117, -1);
        obj->state = (void (*)(struct Actor *))obj_pose_update_if_active_c;
    }
}

/* One frame of a falling hop (set up by jump_velocity): adds dhStep to the height velocity dh, places
   the object at its base point plus the hop offsets, and releases it once it is falling and at or
   below its ground height. */
void anim_steps_obj_fall_step(struct Actor *obj)
{
    s16 *dyPtr;
    s16 *dhPtr;
    u16 dxCopy = obj->dx;

    obj->dx = dxCopy;
    dyPtr = &obj->dy;
    dhPtr = &obj->dh;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + *dyPtr;
    obj->posZ = obj->baseZ + *dhPtr;
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        obj_release((struct PoolObj *)obj);
    }
}

// Jump step that throws a child: the object moves by its offsets (dx, dy damped by 0xFD/0x100,
// dh pulled by dhStep each frame), and at the top of the jump (dh <= 0) it throws a child
// object 0x4138 at its owner's target. The child gets a jump velocity aimed at that point
// (0x0A units in front, 4 units below) and falls until it lands; the object plays action 5
// and keeps falling (obj_damp_step_limit).
void obj_damp_and_spawn_child(struct Actor *obj)
{
    struct Actor *child;
    struct ActorPart *part;
    s32 *ground;
    s32 aimHOfs = 4;
    s32 aimXOfs = 0xA;

    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0)
    {
        part = obj->part;
        child = (struct Actor *)obj_spawn((struct PoolObj *)part, 0x4138, obj->baseX / 0x100 - 0x14, obj->baseY / 0x100 - 1,
                          obj->baseZ / 0x100 + 0x14, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        ((struct ActorDirBits *)&child->flags78)->kind = 1;
        copy_flags77_bits(obj, child);
        child->state = (void (*)(struct Actor *))obj_fall_step_b;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler60 = (void (*)(struct Actor *))obj_start_move_if_zero_b;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->drawGroup = 0xFF;
        sprite_set_action((struct SpriteObj *)child, 0, 0, 0);

        // The child lands at the height of the owner's target and flies there.
        ground = &child->ground;
        part = (obj->owner)->part;
        *ground = part->targetH;
        child->dhStep = jump_velocity(&child->dx, &child->dy, &child->dh,
                                      part->targetX - (child->baseX - aimXOfs),
                                      part->targetY - child->baseY,
                                      child->ground - (child->baseZ - aimHOfs),
                                      0x5C00, 0x466, 0x100, 0);
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        pose_set_mode_2(obj);
        set_slot_value(0x117, -1);
        obj->state = (void (*)(struct Actor *))obj_damp_step_limit;
    }
}

/* One frame of a hop that has been launched and is coming down: damps the X/Y velocities,
 * applies gravity to the height and places the object. When it reaches the part's target
 * height it snaps there and hands over to obj_pose_update_if_active_b. */
void obj_damp_step_limit(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0 && obj->posZ <= obj->part->targetH)
    {
        obj->posZ = obj->part->targetH;
        obj->state = (void (*)(struct Actor *))obj_pose_update_if_active_b;
    }
}

/* One frame of a falling child (launched by the parent's hop, see obj_damp_step_limit for the hop itself):
 * applies gravity (dhStep) to the height offset dh, places the object at base + offset, and once dh has come
 * back to zero and the object is at or below its ground height, it snaps to the ground and is released. */
void obj_fall_step_b(struct Actor *obj)
{
    s16 *dyField;
    s16 *dhField;
    u16 dxValue = obj->dx;

    obj->dx = dxValue;
    dyField = &obj->dy;
    dhField = &obj->dh;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + *dyField;
    obj->posZ = obj->baseZ + *dhField;
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the object's pose has its done bit (0x08) set, runs on_arrive for the object. */
void obj_pose_update_if_active_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        on_arrive(obj);
    }
}

/* Calls on_arrive for the object when its pose's animation has ended (pose flags bit 3). */
void obj_pose_update_if_active_c(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 0x08)
    {
        on_arrive(obj);
    }
}

/* Looks up slot's result for obj. When it is 0, the hop stops: dx reverses and halves (a bounce), dy and
 * dh are cleared, obj moves on to anim_steps_obj_move_step_b and its sprite action is cancelled (-1).
 * Returns the lookup result. */
u32 obj_start_move_if_zero_b(struct Actor *obj, struct Actor *slot)
{
    u32 result = lookup_slot(obj, slot);

    if (result == 0)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = result;
        obj->dh = result;
        obj->state = (void (*)(struct Actor *))anim_steps_obj_move_step_b;
        sprite_set_action((struct SpriteObj *)obj, -1, 0, 0);
    }
    return result;
}

/* Step: switches the object to obj_start_timed_motion_4, which runs timed motion 4; returns 1 (step done). */
u32 obj_to_start_timed_motion_4(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_start_timed_motion_4;
    return 1;
}

/* Step: switches the object to obj_start_timed_motion_2, which runs timed motion 2; returns 1 (step done). */
u32 obj_to_start_timed_motion_2(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_start_timed_motion_2;
    return 1;
}

/* Random choice of the object's next timed motion: sets the state to obj_start_timed_motion_2 or
 * obj_start_timed_motion_4, from one mt19937 roll. Returns 1. */
u32 obj_random_timed_motion_pick(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = (void (*)(struct Actor *))obj_start_timed_motion_2;
    }
    else
    {
        obj->state = (void (*)(struct Actor *))obj_start_timed_motion_4;
    }
    return 1;
}

/* Starts motion 4 (table 0x1B) with a 0x30-frame timer, and sets handler50 to obj_create_part_notify_then_state,
   the step that launches the object. */
void obj_start_timed_motion_4(struct Actor *obj)
{
    obj->timer = 0x30;
    motion_timed(obj, 4, 0x1B);
    obj->savedState = (void (*)(struct Actor *))obj_create_part_notify_then_state;
}

/* Starts motion 2 (table 0x1B) with a 0x30-frame timer; when the timer runs out, the object moves to
 * obj_action2_pose2_then_spawn. */
void obj_start_timed_motion_2(struct Actor *obj)
{
    obj->timer = 0x30;
    motion_timed(obj, 2, 0x1B);
    obj->savedState = (void (*)(struct Actor *))obj_action2_pose2_then_spawn;
}

/* One frame of a falling object: moves X and height by their speeds (height speed drops by 0x5E
   each frame), converts the 1/256-pixel position to screen pixels, and releases the object once it
   has left the left edge (x < -16) or the bottom (y > 272). */
void anim_steps_obj_move_step_b(struct Actor *obj)
{
    s32 pos[3];
    s32 coord;

    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    coord = obj->posX;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[0] = coord >> 8;
    coord = obj->posY;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[1] = coord >> 8;
    coord = obj->posZ;
    if (coord < 0)
    {
        coord += 0xFF;
    }
    pos[2] = coord >> 8;
    offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    if (pos[0] < -16 || pos[1] > 272)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Launches the object: jump_velocity sets its dh step from the dx/dy/dh velocity, sound 0x69 plays,
 * the sprite switches to action 4 and mode 2, then obj_damp_and_spawn_child takes over. */
void obj_create_part_notify_then_state(struct Actor *obj)
{
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x499, 0xFD, 0);
    set_slot_value(0x69, -1);
    sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
    pose_set_mode_2(obj);
    obj->state = (void (*)(struct Actor *))obj_damp_and_spawn_child;
}

/* Starts action 2 with the pose in mode 2, then waits in obj_spawn_child_part until the pose's
 * animation is done and the child can be thrown. */
void obj_action2_pose2_then_spawn(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    pose_set_mode_2(obj);
    obj->state = (void (*)(struct Actor *))obj_spawn_child_part;
}

/* Counts the timer down while the actor waits. When it runs out, the actor joins the default list and
 * moves to its owner's target, 0x800 above it, then waits 8 frames before the next motion step. */
void obj_wait_target_h800_motion(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH + 0x800;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_index_timer_motion_b;
    }
}

// Only the object with index 0 runs this: counts its timer down; when it goes negative the object
// takes a target 0x2800 to the right of its owner's data, starts a motion at speed 0x400 with action 2,
// and moves to obj_index_prep_a_motion_part_b.
void obj_index_timer_motion_b(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer < 0)
        {
            obj->targetX = (obj->owner)->part->targetX + 0x2800;
            obj->targetY = (obj->owner)->part->targetY;
            obj->targetZ = obj->part->targetH;
            ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_index_prep_a_motion_part_b;
        }
    }
}

// Counts the timer down; when it goes negative the object takes its target from its owner's
// data, starts a motion at speed 0x200 with action 8, turns the slot value off, sets the
// timer to 0x18 and moves to obj_index_timer_motion_c.
void obj_target_motion_action8_notify(struct Actor *obj)
{
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        set_slot_value(0x81, -1);
        obj->timer = 0x18;
        obj->state = (void (*)(struct Actor *))obj_index_timer_motion_c;
    }
}

/* For the lead part (index 0): counts down obj->timer, and when it runs out stops the song and sends
 * the object toward its owner's target, 40 px to the side (0x2800 in 1/256 px), then waits for the
 * prep state to finish. */
void obj_index_timer_motion_c(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        s32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s16)timer < 0)
        {
            sound_stop_song(0x81);
            obj->targetX = (obj->owner)->part->targetX + 0x2800;
            obj->targetY = (obj->owner)->part->targetY;
            obj->targetZ = (obj->owner)->part->targetH;
            ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_index_prep_a_motion_part;
        }
    }
}

/* Once obj's index is 0: takes obj off the object list, moves it to its data's target at speed 0x600
 * (flags bit 5 set), starts action 2 and goes on to obj_pose_update_if_index_zero. */
void obj_index_prep_a_motion_part(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x600;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_update_if_index_zero;
    }
}

// For the first part (index 0): takes the object off the list, copies the part's target position,
// marks it active (flag bit 5), starts a motion at speed 0x600 and plays action 2. Then it waits
// in obj_pose_update_if_index_zero_b.
void obj_index_prep_a_motion_part_b(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x600;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_update_if_index_zero_b;
    }
}

/* Step: switches the object to obj_wait_ready_notify_8d_then_state, which waits until no state is
 * busy, then sends slot 0x8D its notice. Returns 1. */
u32 obj_to_wait_ready_notify_8d(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_notify_8d_then_state;
    return 1;
}

/* Step handler: switch the object to obj_wait_ready_notify_8d_then_state_b,
 * which waits until ready, sends notify 0x8d, then moves to state B.
 * Returns 1 so the step runs once. */
u32 obj_to_wait_ready_notify_8d_b(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_notify_8d_then_state_b;
    return 1;
}

/* Picks at random which of the two notify-then-wait states the object enters next; always returns 1. */
u32 obj_random_notify_pick(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = (void (*)(struct Actor *))obj_wait_ready_notify_8d_then_state_b;
    }
    else
    {
        obj->state = (void (*)(struct Actor *))obj_wait_ready_notify_8d_then_state;
    }
    return 1;
}

/* Once the object's index is 0, runs its arrival handler (on_arrive); otherwise does nothing. */
void obj_pose_update_if_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        on_arrive(obj);
    }
}

/* Waits while the world is busy (is_state_busy). Once it is free, sends slot 0x8D its -1 value
 * (set_slot_value) and moves the object on to obj_target_part_motion_speed5. */
void obj_wait_ready_notify_8d_then_state(struct Actor *obj)
{
    if (!is_state_busy())
    {
        set_slot_value(0x8D, -1);
        obj->state = (void (*)(struct Actor *))obj_target_part_motion_speed5;
    }
}

/* State: once the actor's index reaches 0 (it has arrived), finishes it through on_arrive.
 * Otherwise does nothing and waits. */
void obj_pose_update_if_index_zero_b(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        on_arrive(obj);
    }
}

/* Waits until no state is busy. Then sets slot 0x8D to -1 and moves on to obj_target_part_motion_speed2. */
void obj_wait_ready_notify_8d_then_state_b(struct Actor *obj)
{
    if (!is_state_busy())
    {
        set_slot_value(0x8D, -1);
        obj->state = (void (*)(struct Actor *))obj_target_part_motion_speed2;
    }
}

/* Aims the object at its owner's target (X offset by 0x2800, the 40-pixel side step), sets flag bit 5 and a
 * motion speed of 0x500, starts the motion, switches to sprite action 2 and moves on to
 * obj_link_partner_span_start. */
void obj_target_part_motion_speed5(struct Actor *obj)
{
    obj->targetX = (obj->owner)->part->targetX + 0x2800;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = obj->part->targetH;
    ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x500;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_link_partner_span_start;
}

/* Aims obj at its owner's target, 0x2800 to the side, starts a slow motion
 * (speed 0x200) with the flag 0x20 set, puts the sprite in action 2, and then
 * waits 24 frames in obj_anim3_timer24_then_next. */
void obj_target_part_motion_speed2(struct Actor *obj)
{
    obj->targetX = (obj->owner)->part->targetX + 0x2800;
    obj->targetY = (obj->owner)->part->targetY;
    obj->targetZ = obj->part->targetH;
    ((struct ActorFlagBits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_anim3_timer24_then_next;
}

#define POSE_MIRROR 0x40 /* ActorPose.byte11 bit 6 */

#define SFX_HOP 0x8D       /* set_slot_value id: the obj's hop sound */
#define HOP_DAMPING 0xFD   /* jump_velocity damp: X/Y offsets shrink by 0xFD/0x100 per frame */


/* For the first object of a link pair: starts its move 0x2800 to the right of the owner's
   target (same height), at motion speed 0x500, with sprite action 6, and hands over to
   obj_list_setup_anim7. Other objects of the pair are left alone. */
void obj_link_partner_span_start(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        struct ActorPart *data;
        u8 *flags;

        set_slot_value(SFX_HOP, -1);
        obj->targetX = (data = (obj->owner)->part)->targetX + 0x2800;
        obj->targetY = data->targetY;
        obj->targetZ = data->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x500;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_list_setup_anim7;
    }
}

/* For the first object in its chain (index 0): plays sprite action 3, sets the timer to 24 frames,
   and waits in obj_wait_target_h800_motion until it runs out. */
void obj_anim3_timer24_then_next(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->timer = 0x18;
        obj->state = (void (*)(struct Actor *))obj_wait_target_h800_motion;
    }
}

/* Stage 7 of a link pair's first object: sets slot 0x2E to -1, adds the object to the active list,
   installs its three callbacks (two song-0x81 stop wrappers and obj_cb_lookup_link_slot), plays
   sprite action 7 and waits 0x10 frames before obj_target_motion_action8_notify takes over. */
void obj_list_setup_anim7(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        set_slot_value(0x2E, -1);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))part_unlink_clear_81;
        obj->handler5C = (void (*)(struct Actor *))part_lookup_clear_81;
        obj->handler60 = (void (*)(struct Actor *))obj_cb_lookup_link_slot;
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->timer = 0x10;
        obj->state = (void (*)(struct Actor *))obj_target_motion_action8_notify;
    }
}

/* Stops song 0x81, then looks up the link slot for obj with lookup_link_slot. */
u32 obj_cb_lookup_link_slot(struct Actor *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_link_slot(obj, a, b);
}

/* Stops song 0x81, then looks up the object's part (lookup_part). Used as an object callback. */
u32 part_lookup_clear_81(struct Actor *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_part(obj, a, b);
}

/* Stops song 0x81, then calls partner_link_update(obj, a, b) and returns its result. */
u32 part_unlink_clear_81(struct Actor *obj, struct PartnerObj *a, u32 b)
{
    sound_stop_song(0x81);
    return partner_link_update((struct PartnerObj *)obj, a, b);
}

/* Starts the obj's hop to 52 pixels right of its owner's part target, landing at that target's
   height (jump_velocity, damping HOP_DAMPING), with the hop sound and sprite action 2; the hop
   itself goes on in obj_settle_step_roll_bounces. */
void obj_begin_part_to_owner_x52(struct Actor *obj)
{
    struct ActorPart *ownerData;
    s32 groundH;

    obj->targetX = (ownerData = (obj->owner)->part)->targetX + 0x3400;
    obj->targetY = ownerData->targetY;
    obj->targetZ = (groundH = ownerData->targetH);
    obj->ground = groundH;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                obj->targetY - obj->baseY, groundH - obj->baseZ, 0x400, 0x400,
                                HOP_DAMPING, 0);
    set_slot_value(SFX_HOP, -1);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_settle_step_roll_bounces;
}

/* One frame of the obj's hop toward its owner: scales its X/Y offsets by 0xFD/0x100, adds dhStep to
 * its height offset and moves it to base + offsets. Once it falls to the ground it lands there with
 * sprite action 4, picks 0-2 extra hops (spawnLeft), waits 8 frames and goes on in
 * obj_settle_wait_bounce. */
void obj_settle_step_roll_bounces(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->paramA8 = rand_below(3, mt19937_next());
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_settle_wait_bounce;
    }
}

/* State after the obj landed: waits out its timer, then hops in place again (obj_begin_settle)
 * while spawnLeft, the random number of extra hops left, lasts. After the last one it rejoins the
 * default object list and hops halfway to its owner's position (jump_velocity with 1/2 the
 * distance, damping 0xFD/0x100 per frame), with sound 0x8D and sprite action 3. */
void obj_settle_wait_bounce(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerData;
        s32 groundH;

        obj->paramA8--;
        if (obj->paramA8 >= 0)
        {
            obj->state = (void (*)(struct Actor *))obj_begin_settle;
        }
        else
        {
            obj_list_push_default((struct SpriteObj *)obj);
            obj->targetX = (ownerData = (obj->owner)->part)->targetX;
            obj->targetY = ownerData->targetY;
            obj->targetZ = (groundH = ownerData->targetH);
            obj->ground = groundH;
            obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, (obj->targetX - obj->baseX) / 2,
                                        (obj->targetY - obj->baseY) / 2, (groundH - obj->baseZ) / 2, 0x800, 0x200,
                                        0xFD, 0);
            set_slot_value(SFX_HOP, -1);
              sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
              obj->state = (void (*)(struct Actor *))obj_settle_step_land_then_bce4;
        }
    }
}

/* One frame of the obj's first half-way hop toward its owner: damps its X/Y offsets by 0xFD/0x100,
 * adds dhStep to its height offset and moves it to base + offsets. Once it falls to the ground it
 * lands there with sprite action 4, waits 8 frames and hops the rest of the way in
 * obj_wait_timer_hop_then_bd88. */
void obj_settle_step_land_then_bce4(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_wait_timer_hop_then_bd88;
    }
}

/* State after the obj landed halfway (obj_settle_step_land_then_bce4): waits out its timer, then
 * hops the rest of the way onto its owner's position (jump_velocity, damping 0xFD/0x100 per
 * frame) with sound 0x8D and sprite action 3, and flies on in obj_settle_step_land_then_be2c. */
void obj_wait_timer_hop_then_bd88(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerData;
        s32 groundH;

        obj->targetX = (ownerData = (obj->owner)->part)->targetX;
        obj->targetY = ownerData->targetY;
        obj->targetZ = (groundH = ownerData->targetH);
        obj->ground = groundH;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                    obj->targetY - obj->baseY, groundH - obj->baseZ, 0x800, 0x200, 0xFD, 0);
        set_slot_value(SFX_HOP, -1);
          sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
          obj->state = (void (*)(struct Actor *))obj_settle_step_land_then_be2c;
    }
}

/* One frame of the obj's hop onto its owner's position: damps its X/Y offsets by 0xFD/0x100, adds
 * dhStep to its height offset and moves it to base + offsets. Once it falls to the ground it lands
 * there with sprite action 4, waits 16 frames and hops back to its own target point in
 * obj_wait_timer_release_hop_then_bed0. */
void obj_settle_step_land_then_be2c(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 0x10;
        obj->state = (void (*)(struct Actor *))obj_wait_timer_release_hop_then_bed0;
    }
}

/* State after the obj landed on its owner (obj_settle_step_land_then_be2c): waits out its timer,
 * then leaves the object list and hops back to its own target point (its ActorPart's target
 * X/Y/H) with the hop sound and sprite action 2; obj_settle_step_land_arrive flies it there. */
void obj_wait_timer_release_hop_then_bed0(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *part;
        s32 groundH;

        obj_list_remove((struct SpriteObj *)obj);
        obj->targetX = (part = obj->part)->targetX;
        obj->targetY = part->targetY;
        obj->targetZ = (groundH = part->targetH);
        obj->ground = groundH;
        obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                    obj->targetY - obj->baseY, groundH - obj->baseZ, 0x400, 0x400,
                                    HOP_DAMPING, 0);
        set_slot_value(SFX_HOP, -1);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_settle_step_land_arrive;
    }
}

/* One settle step of a bouncing object: damps its horizontal and vertical speed
 * by 0xFD/256, adds the height step, moves it from its base position, and calls
 * on_arrive once it is falling and at or below the ground. */
void obj_settle_step_land_arrive(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        on_arrive(obj);
    }
}

/* One frame of a settling hop: damps the X/Y offsets by HOP_DAMPING/0x100, steps the height by dhStep and places
   the actor at its base plus the offsets. Once it is back on the ground, it waits 8 frames in obj_settle_wait_bounce. */
void obj_settle_step(struct Actor *obj)
{
    obj->dx = obj->dx * HOP_DAMPING / 0x100;
    obj->dy = obj->dy * HOP_DAMPING / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_settle_wait_bounce;
    }
}

// Starts the object settling onto its base point: it hops to the base height on a jump arc
// (damped by HOP_DAMPING), makes the sound 0x8D and plays action 3, then runs obj_settle_step.
void obj_begin_settle(struct Actor *obj)
{
    s32 groundH;

    obj->targetX = obj->baseX;
    obj->targetY = obj->baseY;
    obj->targetZ = (groundH = obj->baseZ);
    obj->ground = groundH;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY, groundH - obj->baseZ, 0xC00, 0x200, HOP_DAMPING, 0);
    set_slot_value(SFX_HOP, -1);
    sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_settle_step;
}

/* Part step: switches the object to obj_wait_free_then_ba20, which waits until no state is busy and
 * then moves it on to obj_begin_part_to_owner_x52. Returns 1. */
u32 part_step_obj_wait_free_then_ba20(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_ba20;
    return 1;
}

/* Waits until no state is busy (is_state_busy is 0), then moves the object on to obj_begin_part_to_owner_x52. */
void obj_wait_free_then_ba20(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_begin_part_to_owner_x52;
    }
}

/* Wait state: counts the timer down, and when it runs out takes the owner's part target (offset 0x2C00
 * in X), sets the object moving at speed 0x400 and switches to obj_wait_index_action3_timer. */
void obj_wait_then_follow_owner(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerPart;
        u8 *flags;

        obj->targetX = (ownerPart = (obj->owner)->part)->targetX + 0x2C00;
        obj->targetY = ownerPart->targetY;
        obj->targetZ = ownerPart->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_wait_index_action3_timer;
    }
}

/* Counts the wait timer down. When it runs out, the actor joins the default list, takes its owner's
 * target position, sets flag 0x20, and moves at its own speed param (param9C, in 8.8 fixed point)
 * for 8 frames before the next state. */
void obj_wait_then_follow_owner_speed(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *data;
        u8 *flags;

        obj_list_push_default((struct SpriteObj *)obj);
        obj->targetX = (data = (obj->owner)->part)->targetX;
        obj->targetY = data->targetY;
        obj->targetZ = data->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = obj->param9C << 8;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))obj_wait_index_then_move_to_data;
    }
}

/* Waits while the object is index 0, counting its timer down. When the timer runs out it leaves the object
   list, moves to its data's target position, starts the 0x600 motion with flag 0x20 set, plays action 5
   and waits for the 0x11A release (obj_wait_index_release_11a). */
void obj_wait_index_then_move_to_data(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        struct ActorPart *data;
        u8 *flags;

        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            obj->targetX = (data = obj->part)->targetX;
            obj->targetY = data->targetY;
            obj->targetZ = data->targetH;
            flags = &obj->flags;
            *flags |= 0x20;
            obj->motionSpeed = 0x600;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_wait_index_release_11a;
        }
    }
}

/* State: each frame shrink the horizontal offset from the base point by 0xFD/0x100 and add dhStep
 * to the height offset. On reaching the ground: snap to it, play action 2, flip the sprite, start
 * sound 0x11A (play_song_at_volume, keeping the volume), and wait 32 frames in obj_wait_then_move_to_edge. */
void obj_drop_until_ground(struct Actor *obj)
{
    obj->dx = obj->dx * 0xFD / 0x100;
    obj->dy = obj->dy * 0xFD / 0x100;
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        struct Sprite *pose;
        s32 attr;
        s32 mirror;
        s32 rest;

        obj->posZ = obj->ground;
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        /* toggle POSE_MIRROR */
        pose = obj->sprite;
        attr = pose->mirror;
        mirror = ((u32)attr << 25) >> 31;
        mirror = mirror ^ 1;
        mirror = mirror << 6;
        rest = ~POSE_MIRROR & attr;
        rest = rest | mirror;
        pose->mirror = rest;
        set_slot_value(0x11A, -1);
        obj->timer = 32;
        obj->state = (void (*)(struct Actor *))obj_wait_then_move_to_edge;
    }
}

// Counts the timer down; when it runs out the object takes its target from the owner's data,
// fixes targetX at 0x11000, flags itself, starts a motion at the speed in paramA4 and moves
// on to obj_wait_then_place_at_owner with the timer at 0x14.
void obj_wait_then_move_to_edge(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        struct ActorPart *ownerData;
        u8 *flags;

        obj->targetX = (ownerData = (obj->owner)->part)->targetX + (obj->param9C << 8);
        obj->targetY = ownerData->targetY;
        obj->targetZ = ownerData->targetH;
        obj->targetX = 0x11000;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = obj->paramA4 << 8;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 0x14;
        obj->state = (void (*)(struct Actor *))obj_wait_then_place_at_owner;
    }
}

/* State: once the move to the edge has ended (index 0) and 20 more frames have passed, joins the
 * object list (handler obj_await_part), reappears paramA0 px right of the owner's target point and
 * walks (action 4) to 4 px right of it at speed paramA4, then goes on with obj_setup_move_to_data. */
void obj_wait_then_place_at_owner(struct Actor *obj)
{
    s32 moving = obj->motionLeft;

    if (moving == 0)
    {
        struct ActorPart *data;
        u8 *flags;
        s32 startX;
        s32 startY;
        s32 startH;

        obj->timer--;
        if ((s16)obj->timer < 0)
        {
            obj_list_push_default((struct SpriteObj *)obj);
            obj->handler5C = (void (*)(struct Actor *))obj_await_part;
            data = (obj->owner)->part;
            startX = data->targetX + (obj->paramA0 << 8);
            obj->baseX = startX;
            obj->posX = startX;
            startY = data->targetY;
            obj->baseY = startY;
            obj->posY = startY;
            startH = data->targetH;
            obj->baseZ = startH;
            obj->posZ = startH;
            obj->targetX = data->targetX + 0x400;
            obj->targetY = data->targetY;
            obj->targetZ = data->targetH;
            flags = &obj->flags;
            *flags |= 0x20; /* moving */
            obj->motionSpeed = obj->paramA4 << 8;
            obj->motionStart = moving;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_setup_move_to_data;
        }
    }
}

/* State: once the object has finished its move (motion index 0), takes it off the object list,
   sends it to its data part's target point as an absolute move at speed 0x400, plays action 2 and
   hands over to obj_wait_index_pose_toggle. */
void obj_setup_move_to_data(struct Actor *obj)
{
    s32 motion = obj->motionLeft;

    if (motion == 0)
    {
        struct ActorPart *part;
        u8 *flags;

        obj_list_remove((struct SpriteObj *)obj);
        obj->targetX = (part = obj->part)->targetX;
        obj->targetY = part->targetY;
        obj->targetZ = part->targetH;
        flags = &obj->flags;
        *flags |= 0x20; /* absolute target */
        obj->motionSpeed = 0x400;
        obj->motionStart = motion;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_wait_index_pose_toggle;
    }
}

/* Looks up part (a, b) for obj. Saves obj's current state; if the lookup finds nothing (result 0), parks obj in obj_await_part_done until its pose is no longer busy. Returns the lookup result. */
u32 obj_await_part(struct Actor *obj, u32 a, u32 b)
{
    u32 result;

    obj->handler54 = (void (*)(struct Actor *))obj->state;
    result = lookup_part(obj, a, b);
    if (result == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_await_part_done;
    }
    return result;
}

/* Waits until the pose is no longer busy, then plays sprite action 2 and resumes the state the object
 * had before it started waiting (savedState). */
void obj_await_part_done(struct Actor *obj)
{
    if (obj->sprite->anim == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj->handler54;
    }
}

/* Once the actor is first in its index slot, stops song 0x11A and hands the actor to on_arrive.
 * Other actors do nothing. */
void obj_wait_index_release_11a(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11A);
        on_arrive(obj);
    }
}

/* Waiting state for the first object of a link pair: plays sprite action 3, arms the timer with
   paramA0 frames, then moves to obj_wait_then_follow_owner_speed. Other objects are left alone. */
void obj_wait_index_action3_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->timer = obj->paramA0;
        obj->state = (void (*)(struct Actor *))obj_wait_then_follow_owner_speed;
    }
}

/* Entry step: moves the actor into obj_wait_free_then_begin_drop, which waits until the state is free and then starts the drop. */
u32 sprite_state_chain_a(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_begin_drop;
    return 1;
}

/* Part step: switches the object to obj_wait_free_then_action2_slot, which waits until the object is not busy before it moves on. Returns 1 (step done). */
u32 sprite_state_chain_b(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_action2_slot;
    return 1;
}

/* Random follow-up to a sprite state: sets obj's next state to one of two waits (action 2 in a free
 * slot, or begin drop), chosen by a random draw. */
u32 sprite_state_random_chain_a(struct Actor *obj)
{
    u32 rnd = mt19937_next();

    if (rand_below(1, rnd) != 0)
    {
        obj->state = (void (*)(struct Actor *))obj_wait_free_then_action2_slot;
    }
    else
    {
        obj->state = (void (*)(struct Actor *))obj_wait_free_then_begin_drop;
    }
    return 1;
}

/* Waits for motion index 0, then stops song 0x11A and sets POSE_MIRROR to the inverse of bit 7 of the pose's
 * byte11 (mirrored while bit 7 is clear), and hands over to on_arrive. */
void obj_wait_index_pose_toggle(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct Sprite *pose;
        s32 flags;
        s32 mirrorBit;
        s32 newFlags;

        sound_stop_song(0x11A);
        pose = obj->sprite;
        flags = pose->mirror;
        mirrorBit = ((u32)flags << 25) >> 31;
        mirrorBit = mirrorBit ^ 1;
        mirrorBit = mirrorBit << 6;
        newFlags = ~POSE_MIRROR & flags;
        newFlags = newFlags | mirrorBit;
        pose->mirror = newFlags;
        on_arrive(obj);
    }
}

/* Waits until no state is busy (is_state_busy() == 0), then moves the object on to obj_begin_drop. */
void obj_wait_free_then_begin_drop(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_begin_drop;
    }
}

/* Waits until no state is busy (is_state_busy is 0), then moves the object on to obj_action2_slot_then_wait. */
void obj_wait_free_then_action2_slot(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_action2_slot_then_wait;
    }
}

/* Starts a drop onto the target's ground height: records that height, computes the fall
 * (jump_velocity with no X/Y travel, air time 0x1400, gravity 0x4CC, HOP_DAMPING), plays the
 * slot 0x30 effect, then hands over to obj_drop_until_ground. */
void obj_begin_drop(struct Actor *obj)
{
    s32 ground_h;

    obj->ground = (ground_h = obj->part->targetH);
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, ground_h - obj->baseZ, 0x1400, 0x4CC, HOP_DAMPING, 0);
    set_slot_value(0x30, -1);
    obj->state = (void (*)(struct Actor *))obj_drop_until_ground;
}

/* Starts the actor's action 2 with sound 0x11A (slot value -1), then waits 0x30 frames in
 * obj_wait_then_follow_owner. */
void obj_action2_slot_then_wait(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x11A, -1);
    obj->timer = 0x30;
    obj->state = (void (*)(struct Actor *))obj_wait_then_follow_owner;
}
u32 rand_below(u32 n, u32 rnd);

/*
 * State: clears world flag 0, plays action 2 and mirrors the sprite, then on a coin flip
 * (rand_below(1) is 0 or 1) either goes on to obj_random_move_b, or starts a move at speed 0x400
 * to the right, to the point at screen X 0x110 (just off the right edge) at the data's height and
 * depth, and goes on to obj_wait_index_release_data.
 */
void obj_random_move_start(struct Actor *obj)
{
    struct ActorPart *data;
    u8 *flags;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 v;
    s32 dist;
    s32 coin;
    struct Sprite *pose;
    s32 poseFlags;
    s32 mirror;
    s32 cleared;

    set_world_flag0(0);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    /* toggle the sprite's mirror bit (byte11 bit 6) */
    pose = obj->sprite;
    poseFlags = pose->mirror;
    mirror = ((u32)poseFlags << 25) >> 31;
    mirror = mirror ^ 1;
    mirror = mirror << 6;
    cleared = -0x41 & poseFlags;
    cleared = cleared | mirror;
    pose->mirror = cleared;
    set_slot_value(0x82, -1);
    coin = rand_below(1, mt19937_next());
    if (coin != 0)
    {
        obj->state = (void (*)(struct Actor *))obj_random_move_b;
    }
    else
    {
        /* the data's target, in pixels, on the screen */
        data = obj->part;
        v = data->targetX;
        if (v < 0)
        {
            v += 0xff;
        }
        screenX = v >> 8;
        v = data->targetY;
        if (v < 0)
        {
            v += 0xff;
        }
        screenY = v >> 8;
        v = data->targetH;
        if (v < 0)
        {
            v += 0xff;
        }
        screenH = v >> 8;
        offset_three_words_camera(&screenX, &screenY, &screenH, 0);
        dist = 0x110 - screenX;
        obj->targetX = obj->part->targetX + dist * 0x100;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x400;
        obj->motionStart = coin;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_wait_index_release_data;
    }
}

/*
 * State: starts a move at speed 0x400 to a random point to the right of the data's target, at most as
 * far as the screen's right edge (screen X 0xF0), at the data's height and depth, and goes on to
 * obj_wait_index_then_slot84.
 */
void obj_random_move_b(struct Actor *obj)
{
    struct ActorPart *data;
    u8 *flags;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 v;
    s32 maxDist;

    /* the data's target, in pixels, on the screen */
    data = obj->part;
    v = data->targetX;
    if (v < 0)
    {
        v += 0xff;
    }
    screenX = v >> 8;
    v = data->targetY;
    if (v < 0)
    {
        v += 0xff;
    }
    screenY = v >> 8;
    v = data->targetH;
    if (v < 0)
    {
        v += 0xff;
    }
    screenH = v >> 8;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    maxDist = 0xf0 - screenX;
    obj->targetX = obj->part->targetX + rand_below(maxDist, mt19937_next()) * 0x100;
    obj->targetY = obj->part->targetY;
    obj->targetZ = obj->part->targetH;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = (void (*)(struct Actor *))obj_wait_index_then_slot84;
}

/*
 * State: waits until the timer goes negative, then starts a move at speed 0x400 to the right, to the
 * point at screen X 0x110 (just off the right edge) at the data's height and depth, plays action 2
 * and goes on to obj_wait_index_release_data.
 */
void obj_wait_then_move_screen(struct Actor *obj)
{
    struct ActorPart *data;
    u8 *flags;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 v;
    s32 dist;

    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        /* the data's target, in pixels, on the screen */
        data = obj->part;
        v = data->targetX;
        if (v < 0)
        {
            v += 0xff;
        }
        screenX = v >> 8;
        v = data->targetY;
        if (v < 0)
        {
            v += 0xff;
        }
        screenY = v >> 8;
        v = data->targetH;
        if (v < 0)
        {
            v += 0xff;
        }
        screenH = v >> 8;
        offset_three_words_camera(&screenX, &screenY, &screenH, 0);
        dist = 0x110 - screenX;
        obj->targetX = obj->part->targetX + dist * 0x100;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_wait_index_release_data;
    }
}


/* Waits for the object at index 0: plays animation 5, sets slot 0x84 to -1, and after a 0x20-frame timer
   moves on to obj_wait_then_move_screen. */
void obj_wait_index_then_slot84(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        set_slot_value(0x84, -1);
        obj->timer = 0x20;
        obj->state = (void (*)(struct Actor *))obj_wait_then_move_screen;
    }
}

/* Once obj's index is 0, releases obj's data and then calls on_arrive(obj). */
void obj_wait_index_release_data(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        release_object_data(obj->part);
        on_arrive(obj);
    }
}

/* Step: switches the object to obj_random_move_start, which starts a random move; returns 1 (step done). */
u32 sprite_state_step_b(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_random_move_start;
    return 1;
}

/* Counts the timer down; when it runs out, starts a sway around the base position along the line to
 * the owner's target: the phase (dx) runs from +0x200 down to -0x200 by a step (dy) that gets smaller
 * the farther away the owner's target is (about 2 + distance / 0x80 frames). */
void obj_timer_compute_step(struct Actor *obj)
{
    struct ActorPart *ownerData;
    s32 quarterX;
    s32 quarterY;
    s32 quarterH;
    s32 quarterDist;
    s32 span;

    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        ownerData = (obj->owner)->part;
        quarterX = (ownerData->targetX - obj->baseX) / 4;
        quarterY = (ownerData->targetY - obj->baseY) / 4;
        quarterH = (ownerData->targetH - obj->baseZ) / 4;
        /* gMathRoutines starts with the integer square root */
        quarterDist = ((s32 (*)(s32))gMathRoutines)(quarterX * quarterX + quarterY * quarterY + quarterH * quarterH);
        span = (quarterDist << 3) + (obj->dx = 0x200);
        /* rounded -0x40000 / span */
        obj->dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((span >> 1) - 0x40000, span);
        obj->handler54 = actor_return_to_base_steps;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))move_states_obj_move_toward_target;
    }
}

/* The sway obj_timer_compute_step starts: advances the offset (dx) by its step (dy) and places
 * the object that far from its base position along the line to the owner's target (8.8 units);
 * once the offset has run down to -0x200, plays action 6 and hands over to
 * obj_pose_active_release_move. */
void move_states_obj_move_toward_target(struct Actor *obj)
{
    s16 x;
    s16 y;
    s16 h;
    struct ActorPart *ownerData;
    s16 *offset = &obj->dx;

    *offset = *offset + obj->dy;
    move_step(&x, &y, &h, (ownerData = (obj->owner)->part)->targetX - obj->targetX, ownerData->targetY - obj->targetY, (obj->owner)->part->targetH - obj->targetZ, *offset);
    obj->posX = obj->baseX + x;
    obj->posY = obj->baseY + y;
    obj->posZ = obj->baseZ + h;
    if (*offset <= -0x200)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_active_release_move;
    }
}

/*
 * When the pose has flag 0x08, the object attaches to its owner's part: it joins the default
 * list, unlinks the part when its handler runs, takes the owner part's target position and
 * raises flags bit 0x20. Then it starts motion at speed 0x200 with action 9, plays slot 0x81,
 * waits 2 frames and moves to obj_wait_index_then_release_move.
 */
void obj_pose_active_attach_unlink(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        struct ActorPart *ownerPart;
        u8 *flags;

        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_unlink_part;
        obj->targetX = (ownerPart = (obj->owner)->part)->targetX;
        obj->targetY = ownerPart->targetY;
        obj->targetZ = ownerPart->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        set_slot_value(0x81, -1);
        obj->timer = 2;
        obj->state = (void (*)(struct Actor *))obj_wait_index_then_release_move;
    }
}

/* Object 0 of its group waits on its timer. When the timer runs out it leaves the object list, stops
 * song 0x81 and starts a move to its owner's target, 52 px to the right (0x3400, 8.8 units), with
 * flags bit 5 set. Then it goes to obj_wait_index_go_idle. */
void obj_wait_index_then_release_move(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        struct ActorPart *ownerData;
        u8 *flags;

        obj->timer--;
        if ((s16)obj->timer < 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            sound_stop_song(0x81);
            obj->targetX = (ownerData = (obj->owner)->part)->targetX + 0x3400;
            obj->targetY = ownerData->targetY;
            obj->targetZ = ownerData->targetH;
            flags = &obj->flags;
            *flags |= 0x20;
            obj->motionSpeed = 0x600;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_wait_index_go_idle;
        }
    }
}

/* State handler: once the object's index has reached zero, it goes back to wait_for_index (idle).
   Does nothing while the index is set. */
void obj_wait_index_go_idle(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Runs partner_link_update for the object and then stops song 0x81; returns the link result. */
u32 obj_unlink_part(struct Actor *obj, struct PartnerObj *partner, u32 mode)
{
    u32 result = partner_link_update((struct PartnerObj *)obj, partner, mode);
    sound_stop_song(0x81);
    return result;
}

// Releases an object whose pose has flag 8 set: takes it off the active list, moves it
// to its part's target position, marks it (flags bit 5), gives it the 0x600 motion speed
// and switches it to the pose-update wait state.
void obj_pose_active_release_move(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        struct ActorPart *part;
        u8 *flags;

        obj_list_remove((struct SpriteObj *)obj);
        obj->targetX = (part = obj->part)->targetX;
        obj->targetY = part->targetY;
        obj->targetZ = part->targetH;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x600;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_wait_index_pose_update;
    }
}

/* Sets the actor's horizontal speed to -100 (0xFF9C) and hands it to move_states_obj_move_toward_target, which walks it back to its base. */
void actor_return_to_base_steps(struct Actor *obj)
{
    obj->dx = 0xFF9C;
    obj->state = (void (*)(struct Actor *))move_states_obj_move_toward_target;
}

/* Step: switches the object to obj_wait_free_then_move_d, which waits until it is free and then moves; returns 1 (step done). */
u32 sprite_state_chain_c(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_move_d;
    return 1;
}

/* Step: switches the object to obj_wait_free_then_cd90, which waits until no state is busy before
 * it moves to the owner's x32 slot. Returns 1. */
u32 sub_080DCCA8(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_free_then_cd90;
    return 1;
}

/* Coin flip between two wait-until-free states: obj_wait_free_then_cd90 and obj_wait_free_then_move_d.
 * Always returns 1. */
u32 sprite_state_random_chain_b(struct Actor *obj)
{
    u32 seed = mt19937_next();

    if (rand_below(1, seed) != 0)
    {
        obj->state = (void (*)(struct Actor *))obj_wait_free_then_cd90;
    }
    else
    {
        obj->state = (void (*)(struct Actor *))obj_wait_free_then_move_d;
    }
    return 1;
}

/* Waits until the world is free (is_state_busy() is 0), then moves the object onto its owner (obj_move_to_owner_x52). */
void obj_wait_free_then_move_d(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_move_to_owner_x52;
    }
}

/* Waits until the object's index reaches 0, then runs its on_arrive handler. */
void obj_wait_index_pose_update(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        on_arrive(obj);
    }
}

/* Waits until no state is busy (is_state_busy() == 0), then moves the object on to obj_move_to_owner_x32_slot. */
void obj_wait_free_then_cd90(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_move_to_owner_x32_slot;
    }
}

/* Starts a motion that takes the object to the owner's target point, offset 0x3400 in x (the owner's
   data holds the target), at speed 0x400 and with the flags' bit 5 set; afterwards the object waits in
   obj_wait_index_action7. */
void obj_move_to_owner_x52(struct Actor *obj)
{
    struct ActorPart *ownerData;
    u8 *flags;

    obj->targetX = (ownerData = (obj->owner)->part)->targetX + 0x3400;
    obj->targetY = ownerData->targetY;
    obj->targetZ = ownerData->targetH;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->state = (void (*)(struct Actor *))obj_wait_index_action7;
}

/* Starts the object moving to a point 0x2000 right of its owner's part target (the owner's slot 0x81
 * is cleared here), then switches to obj_wait_index_action3_pose. */
void obj_move_to_owner_x32_slot(struct Actor *obj)
{
    struct ActorPart *ownerPart;
    u8 *flags;

    obj->targetX = (ownerPart = (obj->owner)->part)->targetX + 0x2000;
    obj->targetY = ownerPart->targetY;
    obj->targetZ = ownerPart->targetH;
    flags = &obj->flags;
    *flags |= 0x20;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    set_slot_value(0x81, -1);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_wait_index_action3_pose;
}

/* Waits while the object's index is not 0. Once it is 0: plays action 7, sets a 0x20-frame timer and
 * moves on to move_states_obj_timer_action8. */
void obj_wait_index_action7(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->timer = 0x20;
        obj->state = (void (*)(struct Actor *))move_states_obj_timer_action8;
    }
}

/* Waiting for index 0: switch the sprite to action 3, set the pose's mode to 1,
 * queue the object on the default list and move on to obj_pose_active_action4. */
void obj_wait_index_action3_pose(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_pose_active_action4;
    }
}

/* Counts the wait timer down; when it runs out, plays sprite action 8 and moves
   on to obj_pose_active_attach_unlink. */
void move_states_obj_timer_action8(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer < 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_attach_unlink;
    }
}

/* While the pose's timed flag (0x8) is set, plays action 4, queues sound 0x62 through
   set_slot_value, sets the timer to 32 and moves on to obj_timer_compute_step. */
void obj_pose_active_action4(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        set_slot_value(0x62, -1);
        obj->timer = 0x20;
        obj->state = (void (*)(struct Actor *))obj_timer_compute_step;
    }
}

/* Moves the object one step: its offset from its base grows 4 px a frame, to the left when the pose is mirrored
 * (byte11 bit 6, 0x40), to the right otherwise. Once it is 16 px past the left edge of the screen it is released. */
void obj_screen_cull_step(struct Actor *obj)
{
    s32 screen[3];

    obj->dx += 4;
    if (obj->sprite->mirror & 0x40)
    {
        obj->posX = obj->baseX - obj->dx;
    }
    else
    {
        obj->posX = obj->baseX + obj->dx;
    }
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posZ / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] <= -0x10)
    {
        obj_release((struct PoolObj *)obj);
    }
}
