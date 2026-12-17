#include "global.h"
#include "structs.h"
#include "struct/sprite.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/actor.h"
#include "actor/map_obj_orbit.h"
#include "actor/pose_steps.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "struct/actor_part.h"
#include "actor/actor_inline.h"

#define POSE_FLAG_ANIM_DONE 0x08 // ActorPose.flags: the current animation has finished

/* Once the pose's animation is done (pose flags bit 3), plays sprite action 0. Then it waits for
   the next index when param9C is 0; otherwise it counts down from paramA0 (0 for param9C 1, 0x96
   for the rest) in map_obj_settle_count. */
void map_obj_settle(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        if (obj->param9C == 0)
        {
            obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
        }
        else
        {
            if (obj->param9C == 1)
            {
                obj->paramA0 = 0;
            }
            else
            {
                obj->paramA0 = 0x96;
            }
            obj->state = (void (*)(struct Actor *))map_obj_settle_count;
        }
    }
}

/* Sets the wait mode (param9C) to 2 and moves obj on to map_obj_wait_action2. Like map_obj_wait_mode0 and
 * map_obj_wait_mode1, it returns 1 for the step. */
s32 unknown_part_steps_0805fde4(struct Actor *obj)
{
    obj->param9C = 2;
    obj->state = (void (*)(struct Actor *))map_obj_wait_action2;
    return 1;
}

/* Puts the object into wait mode 1 (param9C = 1) and hands it to map_obj_wait_action2. Returns 1. */
s32 map_obj_wait_mode1(struct Actor *obj)
{
    obj->param9C = 1;
    obj->state = (void (*)(struct Actor *))map_obj_wait_action2;
    return 1;
}

/* Sets the wait mode (param9C) to 0 and moves the object on to map_obj_wait_action2. Returns 1. */
s32 map_obj_wait_mode0(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = (void (*)(struct Actor *))map_obj_wait_action2;
    return 1;
}

/* Counts down paramA0 one frame. When it runs out, the object goes to wait_for_index. */
void map_obj_settle_count(struct Actor *obj)
{
    obj->paramA0--;
    if (obj->paramA0 < 0)
    {
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Waits until no state is busy (is_state_busy), then plays action 2 on the object, plays sound 0x118
 * (set_slot_value with -1) and moves the object on to map_obj_place_at_base. */
void map_obj_wait_action2(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        set_slot_value(0x118, -1);
        obj->state = (void (*)(struct Actor *))map_obj_place_at_base;
    }
}

/*
 * Puts a map object at its base spot once its pose asks for it (pose flag 8): plays
 * action 3, spawns effect 0x12D5 at the base position (in pixels), and waits in
 * map_obj_action4_wait from then on.
 */
void map_obj_place_at_base(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        effect_spawn_at(0x12D5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))map_obj_action4_wait;
    }
}

/* Once the pose's animation is done, plays sprite action 4 and moves on to map_obj_action5_spawn. */
void map_obj_action4_wait(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))map_obj_action5_spawn;
    }
}
