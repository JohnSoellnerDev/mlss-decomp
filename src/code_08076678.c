#include "global.h"
#include "structs.h"
#include "struct/sprite.h"
#include "struct/actor_cands.h"
#include "struct/actor.h"
#include "struct/actor_flags77.h"
#include "struct/actor_cand.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/anim_sets.h"
#include "actor/place_steps.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "struct/actor_part.h"
#include "struct/world.h"

extern struct World *gWorld;

struct Actor;

/* ActorPose.flags: the current animation has finished. */
#define POSE_ANIM_DONE 0x08


u32 mt19937_next(void);


/* Counts the wait down; each time it runs out, spawns effect 0x23CC at the object's base position and
 * restarts the wait at 10. For index 0 it then switches to slide_finish_then_fire. */
void place_then_wait_slide_b(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0xA;
    }
    if (obj->motionLeft == 0)
    {
        obj->state = (void (*)(struct Actor *))slide_finish_then_fire;
    }
}

/* Counts the wait down; each time it runs out, spawns effect 0x23CC at the object's base position and
 * restarts the wait at 10. For index 0 it then switches to slide_fire_then_finish. */
void place_then_wait_slide_a(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0xA;
    }
    if (obj->motionLeft == 0)
    {
        obj->state = (void (*)(struct Actor *))slide_fire_then_finish;
    }
}

/* Looks for a slot for obj. If one is found it is returned. Otherwise the object ends: effect 0x2423
 * is spawned at its base position (in whole units, /0x100), song 0x8C stops, and the object is released. */
u32 lookup_slot_place_finish(struct Actor *obj, struct Actor *slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found != 0)
    {
        return found;
    }
    effect_spawn_at(0x2423, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
    sound_stop_song(0x8C);
    return 0;
}

/* Once the pose's animation has finished (its flags bit 0x08, ACTOR_POSE_ANIM_DONE), plays sprite
 * action 0 (idle) and clears the state, so the object stops running its state handler. */
void stop_when_pose_active_d(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Step: hands the object over to set_anim_0a_notify_af and reports 1 (done). */
s32 step_to_anim_0a(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))set_anim_0a_notify_af;
    return 1;
}

/* Arms the object for its placement: starts the 3-frame timer if it is idle,
 * records whether the owner's part has a slot (paramA8 = 1) or not (0), then
 * hands over to set_anim_02_place_part. */
s32 set_counter_by_owner_slot(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 3;
    }
    if ((obj->owner)->part->slot == -1)
    {
        obj->paramA8 = 0;
    }
    else
    {
        obj->paramA8 = 1;
    }
    obj->state = (void (*)(struct Actor *))set_anim_02_place_part;
    return 1;
}

/* Moves the actor to the set_anim_0e_next state, which switches it to animation 0x0e. Returns 1. */
s32 step_to_anim_0e(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))set_anim_0e_next;
    return 1;
}

/* Sets the object's phase to 2 and moves it on to set_anim_by_phase_a (the phase-driven animation). Returns 1 (step done). */
s32 sub_0807680C(struct Actor *obj)
{
    obj->dx = 2;
    obj->state = (void (*)(struct Actor *))set_anim_by_phase_a;
    return 1;
}

/* Starts the animation by phase 1 (phase = 1) and hands the object to set_anim_by_phase_a. Returns 1. */
s32 sub_08076820(struct Actor *obj)
{
    obj->dx = 1;
    obj->state = (void (*)(struct Actor *))set_anim_by_phase_a;
    return 1;
}

/* Sets the animation phase to 0 (its siblings sub_08076820 and sub_0807680C set 1 and 2) and moves
 * on to set_anim_by_phase_a. Returns 1 (done). */
s32 sub_08076834(struct Actor *obj)
{
    obj->dx = 0;
    obj->state = (void (*)(struct Actor *))set_anim_by_phase_a;
    return 1;
}

/* Plays sprite action 0xA and sound 0xAF (set_slot_value with -1), then hands over to place_then_start_move. */
void set_anim_0a_notify_af(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
    obj->state = (void (*)(struct Actor *))place_then_start_move;
    set_slot_value(0xAF, -1);
}

/* Starts sprite action 2, sets slot 0x12B, spawns effect 0x243D at the object's base point (in whole
 * pixels), then moves on to start_move_then_wait_slot. */
void set_anim_02_place_part(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    set_slot_value(0x12B, -1);
    effect_spawn_at(0x243D, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj->state = (void (*)(struct Actor *))start_move_then_wait_slot;
}

/* Plays sprite action 0xE on obj, then moves it on to set_anim_0f_start_wait. */
void set_anim_0e_next(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
    obj->state = (void (*)(struct Actor *))set_anim_0f_start_wait;
}

/* First step of the phase-driven animation: starts a 256-frame timer if none is running, plays the
 * action for the current phase (2, 6, or A for later phases), then moves on to set_anim_by_phase_b. */
void set_anim_by_phase_a(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 0x100;
    }
    switch (obj->dx)
    {
    case 0:
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        break;
    case 1:
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        break;
    default:
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        break;
    }
    obj->state = (void (*)(struct Actor *))set_anim_by_phase_b;
}

/* If the object's pose has flag 8, starts animation 0xF (its sprite action) and waits 0x10 frames
   in the wait_phase_world_update state, with target X 0x32 and target height 0. The slot 0x157 is
   cleared to -1. */
void set_anim_0f_start_wait(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        set_slot_value(0x157, -1);
        sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
        obj->timer = 0x10;
        obj->targetX = 0x32;
        obj->targetZ = 0;
        obj->state = (void (*)(struct Actor *))wait_phase_world_update;
        obj->dx = 0x20;
    }
}

/* Once the actor's pose has finished its animation: plays sound 0x6C, switches to the action for the current
 * phase (3, 7, or 11 for later phases), sets the wait counter to 8 and moves on to place_parts_by_phase_then_wait.
 * The move target is taken from paramA0. */
void set_anim_by_phase_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        set_slot_value(0x6C, -1);
        switch (obj->dx)
        {
        case 0:
            sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
            break;
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            break;
        default:
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            break;
        }
        obj->targetX = obj->paramA0;
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))place_parts_by_phase_then_wait;
    }
}

/* Wait state of a world-scrolling actor, one call per frame: scrolls the world item's target X left by 1,
 * counts obj->phase down, and once it reaches 0 hands the object over to periodic_spawn_step. */
void wait_phase_world_update(struct Actor *obj)
{
    add_obj_target_offset((struct MapObj *)((struct ActorCands *)gWorld)->item, -1, 0);
    obj->dx--;
    if (obj->dx <= 0)
    {
        obj->state = (void (*)(struct Actor *))periodic_spawn_step;
    }
}
