#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "actor/actor_motion.h"
#include "actor/glide.h"
#include "actor/parts.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"

#define EFFECT_ACTIVE_BURST 0x230A /* effect_spawn_at type played when the object's place is reached */

// ActorPose.flags: the current animation has finished.
#define POSE_FLAG_ANIM_DONE 0x08

// ActorObj.flags: targetX/targetY/phase are absolute, not relative to the position
// (read and cleared by start_motion).
#define ACTOR_FLAG_ABS_TARGET 0x20

/* Effect 0x151D spawned by obj_pose_active_effect_c; the effect's object is kept here. */

/* Once the object has no child left, plays sprite action 0 (idle) and moves it to wait_for_index. */
void obj_no_sprite_idle_b(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Part step: hands the object over to obj_wait_ready_action2_c and reports 1 (done). */
s32 unknown_part_steps_08065b34(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action2_c;
    return 1;
}

/* Part step: hands a gliding object to glide_obj_wait_ready_action2 and reports the step done (1). */
s32 sub_08065B40(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))glide_obj_wait_ready_action2;
    return 1;
}

/* Queries contact for obj; when there is none (result 0), switches the sprite to action 3 and moves on to obj_pose_active_finish. Returns the query result. */
s32 obj_query_part_action3(struct Actor *obj, s32 a, s32 b)
{
    s32 result = query_contact(obj, a, b);
    if (result == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_finish;
    }
    return result;
}

/* Once the pose reports flag 8, switches to sprite action 3, starts effect 0x151D (kept in
   gEffectFollower), makes the contact query the object's handler and moves on to
   obj_pose_active_finish. */
void obj_pose_active_effect_c(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        gEffectFollower = effect_from_table_obj(obj, 0x151D);
        obj->handler5C = (void (*))obj_query_contact;
        obj->state = (void (*)(struct Actor *))obj_pose_active_finish;
    }
}

/* Finishes a placed sprite: sets slot 0xAD to -1, spawns effect 0xEFF at the object's tile
   position (base x/y/h in 8.8 fixed point, shifted down to whole units), then frees the object. */
void obj_place_sprite_finish_b(struct Actor *obj)
{
    set_slot_value(0xAD, -1);
    effect_spawn_at(0xEFF, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
}

/* Chain step: once the object is no longer busy, plays animation action 2 and moves to obj_active_place_wait. */
void obj_wait_ready_action2_c(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_active_place_wait;
    }
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) on the
 * glide object and moves its state on to obj_pose_active_place_sprite_a. */
void glide_obj_wait_ready_action2(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_place_sprite_a;
    }
}

/* Contact handler (handler5C) for an object: passes the query_contact result for the other object and kind back to the caller. */
s32 obj_query_contact(struct Actor *obj, s32 other, s32 kind)
{
    return query_contact(obj, other, kind);
}

/* Once the object's pose reports flag 8, switches it to sprite action 3, plays the burst effect,
   sets a 0x4A-frame timer, clears slot 0x119 and moves on to obj_timer_spawn_child_b. */
void obj_active_place_wait(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        effect_spawn_at(EFFECT_ACTIVE_BURST, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0x4A;
        set_slot_value(0x119, -1);
        obj->state = (void (*)(struct Actor *))obj_timer_spawn_child_b;
    }
}
