/* Partner-link actors: links to heroes, spawn of motion children, retarget to the owner's part
 * and side-action states. */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/actor.h"
#include "struct/flags79_bits.h"
#include "struct/world.h"
#include "actor/actor_motion.h"
#include "actor/partner_link.h"
#include "gfx/sprite_objects.h"
#include "structs.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "system/ram_routines.h"
#include "globals.h"

/* Pose active, move-to-owner step: once the pose's animation has finished (flags & 8), starts
   action 4 and moves the actor to the owner's part, offset 0x5000 in x, at the same height as
   the base. Then waits 10 frames in actor_timed_effect_then_child. */
void actor_slide_to_owner_part(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x5000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 0xA;
        obj->state = (void (*)(struct Actor *))actor_timed_effect_then_child;
    }
}

/* ActorPose.flags bit: the current animation has finished. */
#define POSE_FLAG_ANIM_DONE 0x08

/* ActorObj.flags79 bit: start_motion's target is an absolute position, not an offset from the actor */
#define ACTOR_MOTION_ABSOLUTE 0x20

/* Actor state: counts frames (sound 0x125 on frame 30) and, once the current animation is done,
 * plays action 6 with effect 0xD7A and spawns a 0x408A child next to the actor that inherits its
 * owner, tag and facing and drifts off (actor_drift_left_release); then plays sound 0x58 and
 * waits for the next animation to end (jump_obj_pose_active_clear_state). */
void obj_spawn_part_child(struct Actor *obj)
{
    struct Actor *child;
    s16 frame;

    frame = ++obj->timer;
    if (frame == 30)
        set_slot_value(0x125, -1);
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        effect_spawn_at(0xD7A, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x408A, obj->baseX / 256 - 17, obj->baseY / 256 + 2,
                          obj->baseZ / 256, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 4;
        child->param9C = obj->param9C;
        child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        child->flags77.bits.unk77_5 = 0;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler58 = (void (*)(struct Actor *))obj_pair_link_state;
        child->handler60 = (void (*)(struct Actor *))actor_lookup_or_remove;
        child->drawGroup = obj->drawGroup;
        child->state = (void (*)(struct Actor *))actor_drift_left_release;
        set_slot_value(0x58, -1);
        obj->state = (void (*)(struct Actor *))jump_obj_pose_active_clear_state;
    }
}

/* Waits for the current animation to end (the pose's flag 8). Then it plays sprite action 0 and clears the object's state to 0 (no state). */
void jump_obj_pose_active_clear_state(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Actor state while moving: spawns effect 0xDB2 at the actor every 10 frames. Once its motion is
 * done (index, the frames left, is 0) it goes back to action 0 and, if paramA0 is set, spawns a
 * 0x408A child at x 1 that inherits its owner, tag and facing and slides along x until it reaches
 * the actor (obj_slide_x_finish); the actor then waits for the child to go
 * (actor_action8_if_no_child). Without paramA0 the actor's state ends. */
void actor_timed_effect_spawn_slide_child(struct Actor *obj)
{
    struct Actor *child;

    if ((s16)--obj->timer <= 0)
    {
        effect_spawn_at(0xDB2, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        obj->timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        if (obj->paramA0 != 0)
        {
            child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x408A, 1, obj->baseY / 256 + 2, obj->baseZ / 256,
                              ((u32)obj->sprite->mirror << 25) >> 31, 1);
            obj->child = child;
            ((struct Flags78Bits *)&child->flags78)->kind = 4;
            copy_flags77_bits(obj, child);
            child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            child->anim = (const u8 *)(s32)obj->anim;
            child->owner = obj->owner;
            child->targetX = obj->baseX;
            child->drawGroup = obj->drawGroup;
            child->state = (void (*)(struct Actor *))obj_slide_x_finish;
            obj->state = (void (*)(struct Actor *))actor_action8_if_no_child;
        }
        else
        {
            obj->state = 0;
        }
    }
}

/* State step: once the pose's animation is done, counts the timer down; at 0 it plays the throw
 * (action paramA4 + 3 with effect 0xD92, or with paramA8 set action paramA4 + 6 and effect
 * 0xD9A), then spawns its projectile (0x408B, or 0x408C) in front of it. The projectile flies
 * at speed 0x300 to the owner's part target and then on to a point as far past it as it
 * started before it (actor_begin_offset_motion). Plays sound 0x85. */
void obj_spawn_child_by_slot(struct Actor *obj)
{
    struct Actor *child;
    s32 timer;
    s32 pastX;
    s32 pastY;

    if (obj->sprite->flags.byte & 8)
    {
        timer = obj->timer;
        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            if (obj->paramA8 == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, obj->paramA4 + 3, 0, 0);
                effect_spawn_at(0xD92, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, obj->paramA4 + 6, 0, 0);
                effect_spawn_at(0xD9A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            }
            obj->state = (void (*)(struct Actor *))actor_idle_reset_alt;
            if (obj->paramA8 == 0)
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x408B, obj->baseX / 0x100 - 0x40, obj->baseY / 0x100 + 2,
                                  obj->baseZ / 0x100 + 0x30, ((u32)obj->sprite->mirror << 25) >> 31, 1);
            }
            else
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x408C, obj->baseX / 0x100 - 0x3C, obj->baseY / 0x100 + 2,
                                  obj->baseZ / 0x100 + 0x1D, ((u32)obj->sprite->mirror << 25) >> 31, 1);
            }
            obj->child = child;
            ((struct Flags78Bits *)&child->flags78)->kind = 2;
            child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
            child->flags77.bits.unk77_5 = 0;
            child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            child->anim = (const u8 *)(s32)obj->anim;
            child->owner = obj->owner;
            child->drawGroup = obj->drawGroup;
            obj_list_push_default((struct SpriteObj *)child);
            child->handler58 = (void (*)(struct Actor *))obj_link_owner;
            child->handler5C = (void (*)(struct Actor *))obj_query_part_finish;

            /* fly to the owner's part target */
            child->targetX = (obj->owner)->part->targetX;
            child->targetY = (obj->owner)->part->targetY;
            child->targetZ = obj->baseZ;
            ((struct HalfBit5 *)&*(u8 *)&child->flags)->bit5 = 1;
            child->motionSpeed = 0x300;
            child->motionStart = 0;
            start_motion((struct MotionObj *)child);
            child->state = (void (*)(struct Actor *))actor_begin_offset_motion;

            /* then on past it: the start point mirrored across the target */
            pastY = (obj->owner)->part->targetY - child->baseY;
            pastX = (obj->owner)->part->targetX - child->baseX;
            child->dh = child->baseZ / 0x100;
            child->dy = ((obj->owner)->part->targetY + pastY) / 0x100;
            child->dx = ((obj->owner)->part->targetX + pastX) / 0x100;
            set_slot_value(0x85, -1);
        }
    }
}

/* While the pose's flag 8 is set, moves the object 0x4000 to the right of its owner's part target,
 * at its base height, with speed 0x100, and sets the timer to 10 (action 3, slot 0x6C) before it
 * waits in obj_timer_place_sprite_then_wait. */
void obj_pose_active_move_high(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x4000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 0xA;
        set_slot_value(0x6C, -1);
        obj->state = (void (*)(struct Actor *))obj_timer_place_sprite_then_wait;
    }
}

/* Counts the object's timer down. When it runs out, spawns effect 0xDB2 at the object's base and
 * restarts it at 10 frames. The first object of the group (index 0) also stops song 0x6C, waits 20
 * frames and goes on to obj_timer_move_sprite. */
void obj_timer_place_sprite_then_wait(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        effect_spawn_at(0xDB2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0xA;
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        obj->timer = 0x14;
        obj->state = (void (*)(struct Actor *))obj_timer_move_sprite;
    }
}

/*
 * Attacker state after its dash: counts the timer down, then charges (action 4, speed 0x200) to
 * 16 px past the target's position and joins the attack list (obj_list_push_default), so that
 * reaching the target (obj_link_owner_move_part) or being countered
 * (obj_lookup_part_b_then_state) decides what happens next. Plays sound 0x83 and leaves dust
 * behind it while it moves (obj_timer_place_sprite_index).
 */
void obj_timer_move_sprite(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x1000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        *(u8 *)&obj->flags |= ACTOR_MOTION_ABSOLUTE;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 10;
        obj->state = (void (*)(struct Actor *))obj_timer_place_sprite_index;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_link_owner_move_part;
        obj->handler60 = (void (*)(struct Actor *))obj_lookup_part_b_then_state;
        set_slot_value(0x83, -1);
    }
}

/* Counts the timer down. Each time it runs out, effect 0xDB2 appears at the base position and
 * the timer reloads to 10 frames. Part 0 then waits 20 frames and moves on to
 * obj_timer_move_part_target. */
void obj_timer_place_sprite_index(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        effect_spawn_at(0xDB2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0xA;
    }
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x14;
        obj->state = (void (*)(struct Actor *))obj_timer_move_part_target;
    }
}

/* Counts the object's timer down. When it runs out, the object switches to action 5, takes its part's
 * target position (height stays at baseH), starts a motion at speed 0x400 and waits 10 frames before
 * placing its sprite (obj_timer_place_sprite_index_zero). */
void obj_timer_move_part_target(struct Actor *obj)
{
    s32 remaining = obj->timer;

    remaining--;
    obj->timer = remaining;
    if ((remaining << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->baseZ;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 0xA;
        obj->state = (void (*)(struct Actor *))obj_timer_place_sprite_index_zero;
    }
}

/* Handler for a charging attacker (its handler60 while it dashes, see obj_timer_move_sprite). If
 * lookup_link_slot finds a link, returns it. Otherwise plays action 1, starts a 20-frame timer and
 * moves on to obj_timer_move_part_target, returning 0. */
u32 obj_lookup_part_b_then_state(struct Actor *obj, struct Actor *b)
{
    register u32 found asm("r4") = lookup_link_slot(obj, b);

    if (found != 0)
        return found;
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->timer = 0x14;
    obj->motionLeft = found;
    obj->state = (void (*)(struct Actor *))obj_timer_move_part_target;
    return 0;
}

/* Linked to its owner: the actor steps onto its part's target (action 5, absolute position)
 * and waits 10 frames before obj_timer_place_sprite_index_zero takes over. */
u32 obj_link_owner_move_part(struct Actor *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    obj->targetX = obj->part->targetX;
    obj->targetY = obj->part->targetY;
    obj->targetZ = obj->baseZ;
    *(u8 *)&obj->flags |= ACTOR_MOTION_ABSOLUTE;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = 0xA;
    obj->state = (void (*)(struct Actor *))obj_timer_place_sprite_index_zero;
    return 0;
}

/* Counts the timer down. Each time it runs out, effect 0xDBB is spawned at the base and the timer is
 * reloaded with 10 frames. For object 0 the sprite is then placed: action 0, and the state is cleared. */
void obj_timer_place_sprite_index_zero(struct Actor *obj)
{
    s32 remaining = obj->timer;
    s32 index;

    remaining--;
    obj->timer = remaining;
    if ((remaining << 16) <= 0)
    {
        effect_spawn_at(0xDBB, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0xA;
    }
    index = obj->motionLeft;
    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Contact handler (handler5C) of a part: returns the contact query_contact finds. When there is none, the part releases itself and returns 0. */
u32 obj_query_part_finish(struct Actor *obj, struct Actor *other, u32 kind)
{
    u32 result = query_contact(obj, other, kind);

    if (result != 0)
    {
        return result;
    }
    obj_release((struct PoolObj *)obj);
    return 0;
}

/* Unlinks obj from its owner (partner_link_update mode 0xFF). Used as a handler: returns 0. */
u32 obj_link_owner(struct Actor *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    return 0;
}

/* Starts an actor's move from its offset (dx, dy, dh, in pixels; the target is that shifted to 1/256 units)
 * for index 0 only: plays action 1, sets the motion (speed 0x300, flag 0x20 in flags79), then waits for the
 * motion to end in actor_release_when_free and plays sound 0xD5. */
void actor_begin_offset_motion(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->targetX = obj->dx << 8;
        obj->targetY = obj->dy << 8;
        obj->targetZ = obj->dh << 8;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x300;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))actor_release_when_free;
        set_slot_value(0xD5, -1);
    }
}

/* Once the pose's animation has finished (POSE_FLAG_ANIM_DONE), plays sprite action 0 and clears the
   object's state to 0 (no state). */
void actor_idle_reset_alt(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* If lookup_slot finds the slot, return it. Otherwise spawn the 0xD82 effect at the actor's
 * position, release the actor and stop song 0x58. */
u32 actor_lookup_or_remove(struct Actor *obj, struct Actor *slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found != 0)
    {
        return found;
    }
    effect_spawn_at(0xD82, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj_release((struct PoolObj *)obj);
    sound_stop_song(0x58);
    return 0;
}

/* Unlinks the object from its owner (partner_link_update, mode 0xFF), then switches it to
 * actor_drift_left_release. */
u32 obj_pair_link_state(struct Actor *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    obj->state = (void (*)(struct Actor *))actor_drift_left_release;
    return 0;
}

/* Slides the object left by its param9C speed each frame. Once its x reaches targetX (the spawning
 * actor's x), the object is released. */
void obj_slide_x_finish(struct Actor *obj)
{
    obj->posX -= obj->param9C;
    if (obj->posX <= obj->targetX)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Moves the actor left by its param9C speed (8.8 units). Once it is 0x40 tiles past the left
   edge of the map, it stops its song (0x58) and is released. */
void actor_drift_left_release(struct Actor *obj)
{
    obj->posX -= obj->param9C;
    if (obj->posX / 0x100 <= -0x40)
    {
        sound_stop_song(0x58);
        obj_release((struct PoolObj *)obj);
    }
}

/* Waiting for the child spawned by actor_timed_effect_spawn_slide_child to go: once obj->child is cleared, plays sprite
 * action 8 and moves the actor to actor_stop_when_pose_active. Does nothing while the child is still there. */
void actor_action8_if_no_child(struct Actor *obj)
{
    if (obj->child == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->state = (void (*)(struct Actor *))actor_stop_when_pose_active;
    }
}

/* Actor state: counts obj->timer down. Each time it runs out, spawns effect 0xDB2 at the actor's base
   position and reloads the timer with 10 frames. Once the move is done (index 0), plays action 5 and
   hands the actor over to obj_spawn_part_child. */
void actor_timed_effect_then_child(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        effect_spawn_at(0xDB2, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
        obj->timer = 10;
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_spawn_part_child;
    }
}



/* ActorPose.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8


/* Part step: hands the object over to actor_action2_then_move_high and reports 1 (done). */
u32 actor_start_action2_then_move_high(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))actor_action2_then_move_high;
    return 1;
}

/* Sets the actor's side mode (3, or 9 when param9C is set) and whether its owner's part
   has a sprite slot (paramA8), then switches it to actor_action_from_a4_notify. */
u32 actor_init_side_mode(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->paramA4 = 3;
    }
    else
    {
        obj->paramA4 = 9;
    }
    if ((obj->owner)->part->slot == -1)
    {
        obj->paramA8 = 0;
    }
    else
    {
        obj->paramA8 = 1;
    }
    obj->state = (void (*)(struct Actor *))actor_action_from_a4_notify;
    return 1;
}

/* Gives the object a default value of 0x180 for param9C if it has none, then switches it to actor_action5_then_spawn_child. Returns 1. */
u32 actor_default_speed(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 0x180;
    }
    obj->state = (void (*)(struct Actor *))actor_action5_then_spawn_child;
    return 1;
}

/* Plays the actor's action 2, then hands the actor to the high-move pose state. */
void actor_action2_then_move_high(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_pose_active_move_high;
}

/* State: releases obj once its index is 0 (its turn in the index queue, as in wait_for_index). Until
 * then the object does nothing. */
void actor_release_when_free(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Plays the side action chosen in paramA4, clears slot 0x88, then waits in actor_side_action_when_active. */
void actor_action_from_a4_notify(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, obj->paramA4, 0, 0);
    set_slot_value(0x88, -1);
    obj->state = (void (*)(struct Actor *))actor_side_action_when_active;
}

/* Once the current animation has ended, clears the actor's state so it stops running its state handler. */
void actor_stop_when_pose_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        obj->state = 0;
    }
}

/* Plays sprite action 5 on the actor, then hands it over to obj_spawn_part_child with its timer reset. */
void actor_action5_then_spawn_child(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_spawn_part_child;
    obj->timer = 0;
}

/* Once the current animation has ended (POSE_FLAG_ANIM_END), plays the side action of the actor's paramA4 base:
 * base + 1 when paramA8 is 0, otherwise base + 4. Then the actor waits in actor_side_action_timer8_child. */
void actor_side_action_when_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, obj->paramA4 + 1, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, obj->paramA4 + 4, 0, 0);
        }
        obj->state = (void (*)(struct Actor *))actor_side_action_timer8_child;
    }
}

/* Once the pose's animation has ended, starts a side action (paramA4 + 2, or + 5 when paramA8 is
 * set) and hands the actor to obj_spawn_child_by_slot after 8 frames. */
void actor_side_action_timer8_child(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, obj->paramA4 + 2, 0, 0);
            obj->timer = 8;
            obj->state = (void (*)(struct Actor *))obj_spawn_child_by_slot;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, obj->paramA4 + 5, 0, 0);
            obj->timer = 8;
            obj->state = (void (*)(struct Actor *))obj_spawn_child_by_slot;
        }
    }
}

/*
 * When the pose's event flag (8) is set: play action 4, sound 0x86 and effect 0x1C07, then spawn
 * object 0x40D3 just above this one and send it (speed 0x400) to 128 pixels above the owner's
 * part target. The child shares this object's owner, tag and flag bits; this object then idles.
 */
void actor_spawn_motion_child(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        set_slot_value(0x86, -1);
        effect_spawn_at(0x1C07, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40D3, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x20, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 6;
        copy_flags77_bits(obj, child);
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler58 = (void (*)(struct Actor *))actor_unlink_partners_and_release;
        child->handler60 = (void (*)(struct Actor *))actor_wait_for_slot;
        child->targetX = (obj->owner)->part->targetX;
        child->targetY = (obj->owner)->part->targetY;
        child->targetZ = (obj->owner)->part->targetH + 0x8000;
        ((struct Flags79Bits *)&child->flags)->bit5 = 1;
        child->motionSpeed = 0x400;
        child->motionStart = 0;
        start_motion((struct MotionObj *)child);
        child->drawGroup = obj->drawGroup;
        child->state = (void (*)(struct Actor *))actor_wait_index_then_timer;
        obj->state = (void (*)(struct Actor *))actor_idle_when_pose_active;
    }
}

// Counts the object's timer down; once it's up (the signed 16-bit timer is <= 0), aims the object at
// its owner's part's target, sets flags79 bit 5, starts motion speed 0x166 and moves on to
// actor_release_when_free_b.
void actor_retarget_to_owner_part(struct Actor *obj)
{
    s32 timer;

    timer = obj->timer;
    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH;
        ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x166;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))actor_release_when_free_b;
    }
}

// Plans a jump from the actor's base position (dx, dy, dh, in px) to its part's target: one step
// per 5 px of ground distance (paramA0), the X/Y distance to cover (paramA4, paramA8), and the
// parabola's curvature (param9C, negative) so the height peaks 0x38 px up halfway and is back at dh
// on landing. actor_arc_move_step then runs the jump.
void actor_plan_arc_path(struct Actor *obj)
{
    s32 deltaX;
    s32 deltaY;
    s32 dist;
    s32 steps;
    s32 halfSteps;
    s32 curve;

    obj->targetX = obj->part->targetX;
    obj->targetY = obj->part->targetY;
    obj->targetZ = obj->part->targetH;
    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseZ / 0x100;
    deltaX = obj->targetX - (obj->dx << 8);
    deltaY = obj->targetY - (obj->dy << 8);
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(deltaX * deltaX + deltaY * deltaY);
    steps = dist / 0x500;
    halfSteps = steps / 2;
    curve = 0x3800 / (halfSteps * halfSteps);
    if (curve == 1)
    {
        curve = 2;
    }
    obj->param9C = -curve;
    obj->paramA0 = steps;
    obj->paramA4 = deltaX;
    obj->paramA8 = deltaY;
    obj->timer = 0;
    obj->state = (void (*)(struct Actor *))actor_arc_move_step;
}

// One frame of the jump planned by actor_plan_arc_path: X/Y move linearly from the
// start point (dx, dy) by (paramA4, paramA8) over paramA0 steps, and the height follows a
// parabola peaking 0x38 above dh. On landing it spawns the impact effect at the part's
// target, makes every partner in state 4 react to the hit, then counts down 30 frames in
// actor_countdown_release_partners. set_slot_value(0x40, -1) plays sound 0x40.
void actor_arc_move_step(struct Actor *obj)
{
    s32 fromApex;
    s32 fromApexSq;
    s32 rise;
    s32 apexHeight;
    s32 slot;
    s32 noSlot;
    s32 odd;
    u32 contactKind;
    s32 *countdown;
    struct Actor *partObj;
    struct ActorPart *part;
    struct Actor *partner;
    u8 *entry;
    s32 i;

    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
    fromApex = (s16)obj->timer - obj->paramA0 / 2;
    fromApexSq = fromApex * fromApex;
    rise = obj->param9C * fromApexSq;
    apexHeight = (obj->dh << 8) + 0x3800;
    obj->posZ = rise + apexHeight;
    obj->timer++;
    if ((s16)obj->timer > obj->paramA0)
    {
        part = obj->part;
        effect_spawn_at(0x1C19, part->targetX / 0x100, part->targetY / 0x100, part->targetH / 0x100, obj);
        partObj = (struct Actor *)((u8 *)obj->part + 8);
        slot = (obj->owner)->part->slot;
        noSlot = -1;
        contactKind = 0x12;
        if (slot != noSlot)
        {
            contactKind = 0x13;
        }
        i = 0;
        countdown = &obj->targetX;
        for (; i < 6; i += 2)
        {
            entry = (u8 *)gWorld->slots[i];
            partner = (struct Actor *)(entry + 8);
            if ((entry[0x7E] & 6) == 4)
            {
                resolve_contact_action((struct PartnerObj *)partObj->owner, (struct PartnerObj *)partner, partner->posX / 0x100, partner->posZ / 0x100, contactKind);
                sprite_set_action((struct SpriteObj *)partner, 1, 0, 0);
            }
            odd = i + 1;
            entry = (u8 *)gWorld->slots[odd];
            partner = (struct Actor *)(entry + 8);
            if ((entry[0x7E] & 6) == 4)
            {
                resolve_contact_action((struct PartnerObj *)partObj->owner, (struct PartnerObj *)partner, partner->posX / 0x100, partner->posZ / 0x100, contactKind);
                sprite_set_action((struct SpriteObj *)partner, 1, 0, 0);
            }
        }
        *countdown = 30;
        obj->state = (void (*)(struct Actor *))actor_countdown_release_partners;
        obj->sprite->flags.bits.bit5 = 1;
        obj->posX = 0x12C00;
        set_slot_value(0x40, -1);
    }
}

/*
 * State: counts the timer down. Every 10 frames it spawns effect 0x1C52 at the base position. When
 * the object's index is 0, it stops song 0x6C, sets action 6 (action 0xE if paramA8 is set), and
 * moves on to actor_spawn_counted_child.
 */
void actor_effect_then_wait_index(struct Actor *obj)
{
    s32 frames = obj->timer;

    frames--;
    obj->timer = frames;
    if ((frames << 16) <= 0)
    {
        obj->timer = 0xA;
        effect_spawn_at(0x1C52, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        }
        obj->timer = 0;
        obj->state = (void (*)(struct Actor *))actor_spawn_counted_child;
    }
}

/*
 * State: each time the animation ends, counts the timer down; at 0 plays action 7 (0xF in the
 * paramA8 variant) and spawns object 0x40D0 at the base with the pose's facing. The child gets
 * flags79 bit 0, this object's flags77 bits 5-6, on_arrive as its arrival handler, unk6C and the
 * owner, and a counter one higher than this one's. Then goes to actor_action8_or_10_timer.
 */
void actor_spawn_counted_child(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        if ((s16)--obj->timer <= 0)
        {
            if (obj->paramA8 == 0)
                sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            else
                sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
            child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40D0, obj->baseX / 0x100, obj->baseY / 0x100,
                              obj->baseZ / 0x100, ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
            obj->child = child;
            ((struct Flags79Bit0 *)&child->flags)->bit0 = 1;
            copy_flags77_bits(obj, child);
            child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            child->anim = (const u8 *)(s32)obj->anim;
            child->owner = obj->owner;
            child->drawDepth = obj->drawDepth + 1;
            obj->state = (void (*)(struct Actor *))actor_action8_or_10_timer;
        }
    }
}

/* State: each time the animation ends, counts the timer down; at 0 clears flags77 bit 5 and
 * targetX, plays sound 0x119, puts this object and its child on action 9 (0x11 in the paramA8
 * variant), starts effect 0x1534 (0x159E) into gEffectFollower, and goes on to
 * actor_action_a_or_12_child with actor_link_partner_then_step as its contact handler. */
void actor_finish_with_child_effect(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_END)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            /* the original rewrites bit 6 with itself */
            obj->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
            obj->flags77.bits.unk77_5 = 0;
            obj->targetX = 0;
            set_slot_value(0x119, -1);
            if (obj->paramA8 == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
                sprite_set_action((struct SpriteObj *)obj->child, 9, 0, 0);
                effectId = 0x1534;
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0x11, 0, 0);
                sprite_set_action((struct SpriteObj *)obj->child, 0x11, 0, 0);
                effectId = 0x159E;
            }
            gEffectFollower = effect_from_table_obj(obj, effectId);
            obj->handler58 = (void (*)(struct Actor *))actor_link_partner_then_step;
            obj->state = (void (*)(struct Actor *))actor_action_a_or_12_child;
        }
    }
}
#define ACTOR_HOME_OFFSET_X 0x4800 /* home point is this far left of the base position */


/* Actor state: once the animation has finished and the timer runs out, flags this as the last
   round (targetX = 1, read by actor_link_partner_then_step), clears slot 0x119, plays the finishing
   action on the actor and its child (0xB, or 0x13 for the paramA8 variant), starts the matching
   effect (kept in gEffectFollower) and moves on to actor_countdown_release_child, with
   actor_link_partner_then_step as the partner-contact handler. */
void actor_finish_child_effect_b(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            obj->targetX = 1;
            set_slot_value(0x119, -1);
            if (obj->paramA8 == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
                sprite_set_action((struct SpriteObj *)obj->child, 0xB, 0, 0);
                effectId = 0x1569;
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0x13, 0, 0);
                sprite_set_action((struct SpriteObj *)obj->child, 0x13, 0, 0);
                effectId = 0x15D3;
            }
            gEffectFollower = effect_from_table_obj(obj, effectId);
            obj->handler58 = (void (*)(struct Actor *))actor_link_partner_then_step;
            obj->state = (void (*)(struct Actor *))actor_countdown_release_child;
        }
    }
}

/*
 * Once the current animation has finished, counts param9C down. While counts remain it plays
 * action 8 (0x10 when paramA8 is set) and goes back to actor_finish_with_child_effect after 8
 * frames. When the count runs out it releases the child, plays action 0xC (0x14 when paramA8 is
 * set) and moves on to actor_start_motion_to_part.
 */
void actor_countdown_release_child(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->param9C--;
        if (obj->param9C > 0)
        {
            if (obj->paramA8 == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
            }
            obj->timer = 8;
            obj->state = (void (*)(struct Actor *))actor_finish_with_child_effect;
        }
        else
        {
            obj_release((struct PoolObj *)obj->child);
            if (obj->paramA8 == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 0x14, 0, 0);
            }
            obj->state = (void (*)(struct Actor *))actor_start_motion_to_part;
        }
    }
}

/*
 * Once the current animation has finished, starts the walk to the actor's part: plays action 0xD,
 * copies the part's target position, sets the motion speed (0x180) and start, starts the motion, and
 * waits 10 frames before actor_effect_then_clear_index.
 */
void actor_start_motion_to_part(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 0xA;
        obj->state = (void (*)(struct Actor *))actor_effect_then_clear_index;
    }
}

/* Partner-contact handler: spawns the link effect at the partner, links the actor to it, then
   either goes to the release countdown (targetX set: the last round) or back to the action step. */
u32 actor_link_partner_then_step(struct Actor *obj, struct Actor *partner)
{
    effect_spawn_at(0x1C4A, partner->baseX / 0x100, partner->baseY / 0x100, partner->baseZ / 0x100, obj);
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);
    if (obj->targetX == 0)
    {
        obj->state = (void (*)(struct Actor *))actor_action_a_or_12_child;
    }
    else
    {
        obj->state = (void (*)(struct Actor *))actor_countdown_release_child;
    }
    return 0;
}

/* Counts the object's timer down. When it runs out, the timer restarts at 10 and effect 0x1C5B
 * plays at the object. An object at index 0 then goes back to action 0 and state 0. */
void actor_effect_then_clear_index(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        obj->timer = 0xA;
        effect_spawn_at(0x1C5B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Once the pose has finished (flags bit 3), plays the finishing action on the actor and its child
   (0xA, or 0x12 when paramA8 is set), starts an 8-frame timer and moves to actor_finish_child_effect_b. */
void actor_action_a_or_12_child(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 0xA, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x12, 0, 0);
            sprite_set_action((struct SpriteObj *)obj->child, 0x12, 0, 0);
        }
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))actor_finish_child_effect_b;
    }
}

/* Once the current animation has finished, plays action 8 (action 0x10 when paramA8 is set),
   sets an 8-frame timer and moves the actor on to actor_finish_with_child_effect. */
void actor_action8_or_10_timer(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
        }
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))actor_finish_with_child_effect;
    }
}

/* Waits for a slot: returns the slot lookup_slot finds. If there is none, the actor moves on to
 * actor_plan_arc_path and returns 0. */
u32 actor_wait_for_slot(struct Actor *obj, u32 slot)
{
    u32 found = lookup_slot(obj, slot);
    if (found == 0)
    {
        obj->state = (void (*)(struct Actor *))actor_plan_arc_path;
        return 0;
    }
    return found;
}

/* gWorld->partners[0..5]: the party slots before the two heroes (6 and 7); actor body 8 bytes in */
#define PARTY_SLOT_COUNT 6
#define PARTNER_BODY_OFFSET 8
/* mode bits (bits 1-2) at this offset of a partners[] entry; partner_link_update only hits
 * PARTNER_MODE_1 and PARTNER_MODE_SHAKEN */
#define PARTNER_MODE_OFFSET 0x7E
#define PARTNER_MODE_MASK 6
#define PARTNER_MODE_1 (1 << 1)
#define PARTNER_MODE_SHAKEN (2 << 1) /* knocked by the landing in actor_arc_move_step */

/* Impact of the actor's attack: spawns effect 0x1C19 at its owner's part, plays sound 0x40, hits
 * each of the two heroes that is in PARTNER_MODE_1 (partner_link_update), then removes itself. */
u32 actor_unlink_partners_and_release(struct Actor *obj)
{
    struct ActorPart *part;
    u8 *entryA;
    u8 *heroA;
    u8 *entryB;
    u8 *heroB;

    part = (obj->owner)->part;
    effect_spawn_at(0x1C19, part->targetX / 0x100, part->targetY / 0x100, part->targetH / 0x100, obj);
    set_slot_value(0x40, -1);
    entryA = (u8 *)gWorld->slots[HERO_SLOT_A];
    heroA = entryA + PARTNER_BODY_OFFSET;
    entryB = (u8 *)gWorld->slots[HERO_SLOT_B];
    heroB = entryB + PARTNER_BODY_OFFSET;
    if ((entryA[PARTNER_MODE_OFFSET] & PARTNER_MODE_MASK) == PARTNER_MODE_1)
    {
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)heroA, 0xFF);
    }
    if ((entryB[PARTNER_MODE_OFFSET] & PARTNER_MODE_MASK) == PARTNER_MODE_1)
    {
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)heroB, 0xFF);
    }
    obj->state = 0;
    obj_release((struct PoolObj *)obj);
    return 0;
}

/*
 * Counts targetX down (actor_arc_move_step sets it to 30 on landing); at zero, every party
 * member the landing knocked returns to its idle action (or just stops), and the actor goes away.
 */
void actor_countdown_release_partners(struct Actor *obj)
{
    u8 *entry;
    struct Actor *partner;
    s32 i;
    s32 odd;
    s32 countdown;

    countdown = obj->targetX - 1;
    obj->targetX = countdown;
    if (countdown <= 0)
    {
        for (i = 0; i < PARTY_SLOT_COUNT; i += 2)
        {
            entry = (u8 *)gWorld->slots[i];
            partner = (struct Actor *)(entry + PARTNER_BODY_OFFSET);
            if ((entry[PARTNER_MODE_OFFSET] & PARTNER_MODE_MASK) == PARTNER_MODE_SHAKEN)
            {
                if (partner->part->hp != 0)
                {
                    sprite_set_action((struct SpriteObj *)partner, 0, 0, 0);
                }
                else
                {
                    obj_stop(partner);
                }
            }
            odd = i + 1;
            entry = (u8 *)gWorld->slots[odd];
            partner = (struct Actor *)(entry + PARTNER_BODY_OFFSET);
            if ((entry[PARTNER_MODE_OFFSET] & PARTNER_MODE_MASK) == PARTNER_MODE_SHAKEN)
            {
                if (partner->part->hp != 0)
                {
                    sprite_set_action((struct SpriteObj *)partner, 0, 0, 0);
                }
                else
                {
                    obj_stop(partner);
                }
            }
        }
        obj->state = 0;
        obj_release((struct PoolObj *)obj);
    }
}

/* Frees the actor once it has arrived, if it's the index-0 one; the other actors stay in this
 * state. Set by actor_retarget_to_owner_part when the actor's timer runs out. */
void actor_release_when_free_b(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* An actor with index 0 waits 8 frames, then retargets to its owner's part (actor_retarget_to_owner_part). */
void actor_wait_index_then_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 8;
        obj->state = (void (*)(struct Actor *))actor_retarget_to_owner_part;
    }
}

/* Idle state: once the current pose's animation is over (POSE_FLAG_ANIM_DONE), resets the sprite action and
 * goes back to state 0. */
void actor_idle_when_pose_active(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = 0;
    }
}

/* Sets the home side (paramA8) to 1, the counterpart of actor_set_home_side0, and moves the actor on to
 * actor_set_home_and_motion. Returns 1. */
u32 actor_set_home_side1(struct Actor *obj)
{
    obj->paramA8 = 1;
    obj->state = (void (*)(struct Actor *))actor_set_home_and_motion;
    return 1;
}

/* Sets the actor's home side to 0 (paramA8 = 0) and hands it to actor_set_home_and_motion. Returns 1. */
u32 actor_set_home_side0(struct Actor *obj)
{
    obj->paramA8 = 0;
    obj->state = (void (*)(struct Actor *))actor_set_home_and_motion;
    return 1;
}

/* Switches the actor to the action2-then-action3 state; returns 1 to report the change. */
u32 actor_start_action2_then_action3(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))actor_action2_then_action3;
    return 1;
}

/* Sends the actor back to its home point: plays action 5, sets an absolute motion target
   ACTOR_HOME_OFFSET_X left of the base position, starts the move at speed 0x180, then plays
   the wait-and-effect state (song 0x6C) for 10 frames. */
void actor_set_home_and_motion(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    obj->targetX = obj->baseX - ACTOR_HOME_OFFSET_X;
    obj->targetY = obj->baseY;
    obj->targetZ = obj->baseZ;
    ((struct Flags79Bits *)&obj->flags)->bit5 = 1;
    obj->motionSpeed = 0x180;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    obj->timer = 0xA;
    set_slot_value(0x6C, -1);
    obj->state = (void (*)(struct Actor *))actor_effect_then_wait_index;
}

/* Plays sprite action 2 on the actor and moves it to actor_action3_spawn_effect, which waits for
   that animation to finish before switching to action 3. */
void actor_action2_then_action3(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))actor_action3_spawn_effect;
}

/* Actor state: once the current animation has finished, switches the actor to action 3, plays
   slot 0x10C, spawns effect 0x1BFE at the base position (each coordinate divided by 0x100) with
   the actor as owner, and moves on to actor_spawn_motion_child. */
void actor_action3_spawn_effect(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        set_slot_value(0x10C, -1);
        effect_spawn_at(0x1BFE, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))actor_spawn_motion_child;
    }
}
