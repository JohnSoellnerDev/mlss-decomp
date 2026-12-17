#include "global.h"
#include "structs.h"
#include "struct/sprite.h"
#include "struct/actor_cands.h"
#include "struct/actor.h"
#include "struct/actor_flags77.h"
#include "struct/actor_cand.h"
#include "actor/actor_motion.h"
#include "actor/place_steps.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "actor/actor_candidates.h"

extern struct World *gWorld;

struct PartnerObj;

/* ActorPose.flags bit: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08



/* State: once obj's animation ends (pose flag 8), lifts it 12 px (posH += 0xC00), starts action 0xB
 * and sound 0x8C (stopped again in drift_then_wait_index), and starts a move at speed 0x380 to its
 * owner's part target, 12 px up (flags79 bit 5 set). Then pushes obj on the object list with the
 * handlers unlink_then_move_end / lookup_part_then_wait, clears timer (the pose value
 * drift_then_wait_index raises), waits 10 frames before its first trail effect and goes on to
 * drift_then_wait_index. */
void place_then_start_move(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->posZ += 0xC00;
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        set_slot_value(0x8C, -1); /* plays sound 0x8C */
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH + 0xC00;
        ((struct ActorFlags79 *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x380;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*))unlink_then_move_end;
        obj->handler5C = (void (*))lookup_part_then_wait;
        obj->param9C = 0;
        obj->timer = 10;
        obj->state = (void (*)(struct Actor *))drift_then_wait_index;
    }
}

/* Each frame raises obj's timer by 0x1000 and stores it in the pose's unkC. Every 10 frames of obj->wait
 * it spawns trail effect 0x2490 at the object's base point, 12 px up. The object at index 0 stops sound 0x8C,
 * waits 16 frames and goes on to move_speed280_then_wait. */
void drift_then_wait_index(struct Actor *obj)
{
    obj->param9C += 0x1000;
    obj->sprite->rotation = obj->param9C;
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x2490, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 0xC, obj);
        obj->timer = 0xA;
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x8C);
        obj->timer = 0x10;
        obj->state = (void (*)(struct Actor *))move_speed280_then_wait;
    }
}

/* State: counts obj->wait down; when it reaches zero, moves obj to its part's target, lifted 12 px
 * (targetH += 0xC00), sets flags79 bit 5 and starts the motion at speed 0x280. Then waits 10 frames
 * and goes on to drift_back_then_index. */
void move_speed280_then_wait(struct Actor *obj)
{
    s32 flags;

    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH + 0xC00;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 0xA;
        obj->state = (void (*)(struct Actor *))drift_back_then_index;
    }
}

/* Each frame, drifts obj's timer back by 0x1000 and copies it into the pose's unkC. Every 10 frames
   (wait counts down) it spawns effect 0x2499 at the base, 12 pixels lower. Once obj->index runs out,
   it lands: height and pose offset go to 0, the sprite plays action 0xC, and it moves on to
   stop_when_pose_active_b. */
void drift_back_then_index(struct Actor *obj)
{
    s32 index;

    obj->param9C += -0x1000;
    obj->sprite->rotation = obj->param9C;
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x2499, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 0xC, obj);
        obj->timer = 0xA;
    }
    index = obj->motionLeft;
    if (index == 0)
    {
        obj->posZ = index;
        obj->sprite->rotation = index;
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->state = (void (*)(struct Actor *))stop_when_pose_active_b;
    }
}

// Counts obj->wait down. When it runs out, plays action 0xD, moves the object to its part's
// target at motion speed 0x300 (flags bit 5 set) and switches to keep_index_then_wait.
void action_move_speed300_then_wait(struct Actor *obj)
{
    s32 flags;

    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))keep_index_then_wait;
    }
}

/* While the actor's index is 0, plays action 0 and drops the state, so the actor waits there. */
void keep_index_then_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Returns the part lookup's result when it is nonzero. Otherwise it stops song 0x8C, puts the object into
   sprite action 1 and into action_move_speed300_then_wait with a 30-frame wait, and returns 0. */
s32 lookup_part_then_wait(struct Actor *obj, u32 a, u32 b)
{
    s32 slot = lookup_part(obj, a, b);

    if (slot != 0)
    {
        return slot;
    }
    sound_stop_song(0x8C);
    obj->posZ = slot;
    obj->sprite->rotation = slot;
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 0x1E;
    obj->state = (void (*)(struct Actor *))action_move_speed300_then_wait;
    return 0;
}

/* Stops song 0x8C, unlinks obj from partner (mode 0xFF), clears its wait and hands it to
 * move_speed280_then_wait. */
s32 unlink_then_move_end(struct Actor *obj, struct PartnerObj *partner)
{
    sound_stop_song(0x8C);
    partner_link_update((struct PartnerObj *)obj, partner, 0xFF);
    obj->timer = 0;
    obj->state = (void (*)(struct Actor *))move_speed280_then_wait;
    return 0;
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), plays sprite action 0 and clears the
   object's state to 0 (no state). */
void stop_when_pose_active_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Returns the object's link slot if lookup_link_slot finds one. Otherwise it leaves the object list,
 * plays action 1, waits 30 frames and hands over to loop_targets_then_move, returning 0. */
s32 lookup_part_b_then_prep(struct Actor *obj)
{
    u32 slot = lookup_link_slot(obj);

    if (slot != 0)
    {
        return slot;
    }
    obj_list_remove((struct SpriteObj *)obj);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 0x1E;
    obj->state = (void (*)(struct Actor *))loop_targets_then_move;
    return 0;
}

/* Unlinks the object from partner (partner_link_update, mode 0xFF), then switches it to
 * pose_action7_place_then_move. */
s32 unlink_then_step_64c8(struct Actor *obj, struct PartnerObj *partner)
{
    partner_link_update((struct PartnerObj *)obj, partner, 0xFF);
    obj->state = (void (*)(struct Actor *))pose_action7_place_then_move;
    return 0;
}

void stop_when_pose_active_c(struct Actor *obj)
{
    /* Waits until the current pose animation has finished; then stops the sprite and returns the object to idle (state 0). */
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Once the pose is ready (flag 8): plays sprite action 7, clears slot 0x12B, spawns the placement
 * effect at the object's base, and moves on to pose_start_move_then_wait. */
void pose_action7_place_then_move(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        set_slot_value(0x12B, -1);
        effect_spawn_at(0x2479, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))pose_start_move_then_wait;
    }
}

/* Once the actor's pose has its 0x08 flag set, starts action 5 with a 4-frame wait, clears its
 * flags77 bits 5 and 6, sets the arrive callback and the lookup handler, and moves to effect_timer_step. */
void pose_action5_prep_then_effect(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->timer = 4;
        obj->flags77.bits.unk77_6 = 0;
        obj->flags77.bits.unk77_5 = 0;
        obj->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler60 = (void (*))lookup_part_b_then_prep;
        obj->state = (void (*)(struct Actor *))effect_timer_step;
    }
}

/* Idle state of an item marker: moves the item one unit right each frame while obj->phase counts
 * down. When the count runs out it puts the item back at the origin and clears obj's state. */
void phase_wait_idle(struct Actor *obj)
{
    add_obj_target_offset((struct MapObj *)((struct ActorCands *)gWorld)->item, 1, 0);
    obj->dx--;
    if (obj->dx <= 0)
    {
        set_obj_target((struct MapObj *)((struct ActorCands *)gWorld)->item, 0, 0);
        obj->state = 0;
    }
}

/* Last state of the thrower after its loops run out (see periodic_spawn_step). It waits here until
 * the item it threw last is gone (obj->child is 0). Then it plays the pose 0x10 action, goes on to
 * menu_cursor_place_step, spawns effect 0x23DE at its base position and plays sound 0x46. */
void child_gone_place_notify(struct Actor *obj)
{
    if (obj->child == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
        obj->state = (void (*)(struct Actor *))menu_cursor_place_step;
        effect_spawn_at(0x23DE, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        set_slot_value(0x46, -1);
    }
}
