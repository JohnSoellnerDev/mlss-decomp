/* Base-move actors: approach and move-to-owner flights, drop to base, hover and linked waits,
 * with their sprite actions. */

#include "global.h"
#include "struct/flags78_bits.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/actor_flags77_byte.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/base_moves.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_inline.h"

/* gParamTable is indexed by ActorObj.param9C (the variant, 0 or 1). */
struct ParamEntry
{
    s32 dx;       /* move target: pixels from the owner part's target (obj_begin_table_move) */
    s32 dy;
    s32 dh;
    s32 speed;    /* motionSpeed of that move */
    s32 unk10;    /* timer after the move (obj_tick_action4_timer) */
    s32 unk14;    /* jump height in pixels above the owner part's target (obj_begin_table_jump) */
    s32 unk18;    /* motionSpeed of the jump */
    s32 unk1C;    /* timer after the jump (obj_tick_wait_table_timer) */
    s32 duration; /* frames between the effects obj_tick_counter_place spawns (paramA4) */
};
extern struct ParamEntry gParamTable[];

// Once the current pose is done (pose flag 8): plays sound 0xD9 and sends obj (speed 0x380, flags
// bit 5) to the point two thirds of the way from its owner's part target to the stored params point,
// 0x30 pixels above that point's height, with action 4, spawns effect 0x1071 at its base and moves
// on to obj_begin_hover_at_base.
void obj_pose_active_aim_at_owner_part(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *part;
    u8 *flags;

    if (obj->sprite->flags.byte & 8)
    {
        set_slot_value(0xD9, -1);
        owner = obj->owner;
        obj->targetX = (part = owner->part)->targetX + ((obj->param9C << 8) - part->targetX) * 2 / 3;
        obj->targetY = part->targetY + ((obj->paramA0 << 8) - part->targetY) * 2 / 3;
        obj->targetZ = (obj->paramA4 + 0x30) << 8;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x380;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(0x1071, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_begin_hover_at_base;
    }
}

/* Once the current animation has ended: restarts sound 0xD9 and flies (speed 0x380, action 4) to a
 * point a third of the way from the owner's part to obj's home point (param9C, paramA0, saved in
 * pixels by obj_store_base_as_params), 0x30 above the home height. Spawns effect 0x1071 at the
 * base point and goes on to obj_begin_idle_at_base. */
void obj_begin_approach(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *part;
    u8 *flags;

    if (obj->sprite->flags.byte & 8) /* animation over */
    {
        sound_stop_song(0xD9);
        set_slot_value(0xD9, -1);
        owner = obj->owner;
        obj->targetX = (part = owner->part)->targetX + ((obj->param9C << 8) - part->targetX) / 3;
        obj->targetY = part->targetY + ((obj->paramA0 << 8) - part->targetY) / 3;
        obj->targetZ = (obj->paramA4 + 0x30) << 8;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x380;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(0x1071, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_begin_idle_at_base;
    }
}

// The lead object (index 0) goes back to its base point at 0x3000 below it, at speed 0x280, and
// idles there (action 5) until the owner releases it; the other objects do nothing.
void obj_begin_idle_at_base(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    s32 bits;

    if (index == 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ - 0x3000;
        bits = obj->flags;
        bits |= 0x20;
        obj->flags = bits;
        obj->motionSpeed = 0x280;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*))(s32 (*)(struct Actor *, u32))obj_unlink_reset;
        bits = obj->flags77.byte;
        bits |= 0x20;
        obj->flags77.byte = bits;
        obj->timer = 0;
        obj->paramA8 = 0;
        obj->state = (void (*)(struct Actor *))obj_count_timer_then_move;
    }
}

/* Once the current animation has ended: restarts sound 0xD9 and flies (speed 0x380, action 4) to the
 * owner's part, 0x30 pixels above obj's home height, or 0x48 if obj_count_timer_then_move saw the
 * owner off the ground (paramA8). Spawns effect 0x1071 at the base point and goes on to
 * obj_begin_drop_to_base. */
void obj_begin_move_to_owner(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *part;
    u8 *flags;

    if (obj->sprite->flags.byte & 8) /* animation over */
    {
        sound_stop_song(0xD9);
        set_slot_value(0xD9, -1);
        owner = obj->owner;
        obj->targetX = (part = owner->part)->targetX;
        obj->targetY = part->targetY;
        if (obj->paramA8 == 0)
        {
            obj->targetZ = (obj->paramA4 + 0x30) << 8;
        }
        else
        {
            obj->targetZ = (obj->paramA4 + 0x48) << 8;
        }
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x380;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(0x1071, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))obj_begin_drop_to_base;
    }
}

/* State after obj_begin_move_to_owner, for the first object (index 0). It restarts sound 0xD9 and
 * drops to the base point: speed 0x280, action 5, to 0x50 pixels below its base height (0x60 when
 * timer is set). Then it goes on to obj_begin_move_to_params. */
void obj_begin_drop_to_base(struct Actor *obj)
{
    u8 *flags;

    if (obj->motionLeft == 0)
    {
        sound_stop_song(0xD9);
        set_slot_value(0xD9, -1);
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        if ((s16)obj->timer == 0)
            obj->targetZ = obj->baseZ - 0x5000;
        else
            obj->targetZ = obj->baseZ - 0x6000;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_begin_move_to_params;
    }
}

struct PoseBit11
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

void obj_begin_move_to_params(struct Actor *obj)
{
    /* When index is 0, takes the move target from params 9C/A0/A4 (in whole units, stored 8.8), sets the
       move flag and speed 0x300, starts the motion, plays sprite action 6 and waits in obj_wait_action7. */
    s32 idx = obj->motionLeft;
    s32 f;

    if (idx == 0)
    {
        obj->targetX = obj->param9C << 8;
        obj->targetY = obj->paramA0 << 8;
        obj->targetZ = obj->paramA4 << 8;
        f = obj->flags;
        f |= 0x20;
        obj->flags = f;
        obj->motionSpeed = 0x300;
        obj->motionStart = idx;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        ((struct PoseBit11 *)&obj->sprite->mirror)->bit6 = 0;
        obj->state = (void (*)(struct Actor *))obj_wait_action7;
    }
}

/* Unlinks obj from its partner, makes it the first object of its group (index 0), and moves it on to
   obj_begin_move_to_params. Used as the handler58 callback. */
u32 obj_unlink_reset(struct Actor *obj, struct PartnerObj *partner, u32 mode)
{
    partner_link_update((struct PartnerObj *)obj, partner, mode);
    obj->motionLeft = 0;
    obj->state = (void (*)(struct Actor *))obj_begin_move_to_params;
    return 0;
}

/* Once the object is index 0 of its group, plays sprite action 7 and moves on to obj_action0_to_idle. */
void obj_wait_action7(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_action0_to_idle;
    }
}

/* Counts the object's timer up (it stops at 0x3FFF). While the owner's base height is above 0, paramA8 is
 * set. An index-0 object then takes action 3, its pose gets mode 0x10 and it moves to its owner. */
void obj_count_timer_then_move(struct Actor *obj)
{
    if (obj->timer <= 0x3FFF)
    {
        if ((obj->owner)->baseZ > 0)
        {
            obj->paramA8 = 1;
        }
    }
    obj->timer++;
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = (void (*)(struct Actor *))obj_begin_move_to_owner;
    }
}

/* For object 0 only: moves it to 0x30 pixels above its base point (8.8 fixed point), sets the
   flag 0x20 and a slow speed (0x280), starts the motion and plays action 5. The state then goes
   on to obj_action3_begin. */
void obj_begin_hover_at_base(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    s32 flags;

    if (index == 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ - 0x3000;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x280;
        obj->motionStart = index;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_action3_begin;
    }
}

/* Copies the object's base position into its arc params (in whole pixels, base / 0x100), then
 * switches the object to base_moves_obj_wait_ready_action2. Returns 1. */
s32 obj_store_base_as_params(struct Actor *obj)
{
    obj->param9C = obj->baseX / 0x100;
    obj->paramA0 = obj->baseY / 0x100;
    obj->paramA4 = obj->baseZ / 0x100;
    obj->state = (void (*)(struct Actor *))base_moves_obj_wait_ready_action2;
    return 1;
}

/* While the object's pose has flag 8 set, plays sprite action 0 and moves it to wait_for_index. */
void obj_action0_to_idle(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* For the first object in its group (index 0), starts sprite action 3 and moves the object to the
   approach state (obj_begin_approach); the pose is flagged with mode 0x10. */
void obj_action3_begin(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = (void (*)(struct Actor *))obj_begin_approach;
    }
}

/* Waits until the world is free (is_state_busy() is 0), then starts the ready action (2) on the
 * object and moves its state on to obj_action3_wait_pose, which waits for the pose to be ready. */
void base_moves_obj_wait_ready_action2(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_action3_wait_pose;
    }
}

/* Waits until the object's pose has its flag 8 set; then plays action 3, sets the pose's mode to 0x10
 * and moves the object to obj_pose_active_aim_at_owner_part. */
void obj_action3_wait_pose(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = (void (*)(struct Actor *))obj_pose_active_aim_at_owner_part;
    }
}

/* Counts paramA0 up to paramA4 (the frames between placements). Each time it gets there, it starts
   again from 0 and spawns a placement effect at the unit's base: 0x125C for variant 0, 0x1274
   for the other variant (param9C). */
void obj_tick_counter_place(struct Actor *obj)
{
    obj->paramA0++;
    if (obj->paramA0 >= obj->paramA4)
    {
        obj->paramA0 = 0;
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x125C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x1274, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
    }
}

/* State: once no other state is busy, plays action 2, spawns the variant's effect (0x1254 for
 * variant 0, else 0x126C) at obj's base point in pixels, plays sound 0x88 (set_slot_value queues
 * the song) and goes on to obj_begin_table_move. */
void base_moves_obj_wait_ready_place_sprite(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x1254, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            set_slot_value(0x88, -1);
        }
        else
        {
            effect_spawn_at(0x126C, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            set_slot_value(0x88, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_begin_table_move;
    }
}

/* State: once the pose's animation ends, moves to the owner part's target plus the variant's
 * gParamTable offset at its speed, plays action 3, restarts the effect counter (one effect every
 * `duration` frames, see obj_tick_counter_place), starts sound 0xD8 (variant 0) or 0xD9 and waits
 * for the move in obj_tick_action4_timer. */
void obj_begin_table_move(struct Actor *obj)
{
    s32 variant;
    struct ActorPart *part;
    u8 *flags;

    if (obj->sprite->flags.byte & 8)
    {
        variant = obj->param9C;
        obj->targetX = (part = (obj->owner)->part)->targetX + (gParamTable[variant].dx << 8);
        obj->targetY = part->targetY + (gParamTable[variant].dy << 8);
        obj->targetZ = part->targetH + (gParamTable[variant].dh << 8);
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = gParamTable[variant].speed;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->paramA0 = 0;
        obj->paramA4 = gParamTable[variant].duration;
        if (obj->param9C == 0)
        {
            set_slot_value(0xD8, -1);
        }
        else
        {
            set_slot_value(0xD9, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_tick_action4_timer;
    }
}

/* State (after obj_timer_down_action5): keeps spawning the variant's trail effects
 * (obj_tick_counter_place); once the pose's animation ends, jumps up to the variant's gParamTable
 * height (unk14 pixels) above the owner part's target at its speed (unk18), plays action 6 and waits
 * for the jump in obj_tick_wait_table_timer. */
void obj_begin_table_jump(struct Actor *obj)
{
    s32 variant;
    struct ActorPart *part;
    u8 *flags;

    obj_tick_counter_place(obj);
    if (obj->sprite->flags.byte & 8) /* animation over */
    {
        variant = obj->param9C;
        obj->targetX = (part = (obj->owner)->part)->targetX;
        obj->targetY = part->targetY;
        obj->targetZ = part->targetH + (gParamTable[variant].unk14 << 8);
        flags = &obj->flags;
        *flags |= 0x20; /* start_motion: targetX/Y/H are a position, not an offset */
        obj->motionSpeed = gParamTable[variant].unk18;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj_list_push_default((struct SpriteObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_tick_wait_table_timer;
    }
}

/* Keeps spawning the variant's trail effects (obj_tick_counter_place). Once the object's index is 0, it
 * loads the variant's timer after the jump (gParamTable unk1C) and moves on to obj_timer_down_idle7. */
void obj_tick_wait_table_timer(struct Actor *obj)
{
    obj_tick_counter_place(obj);
    if (obj->motionLeft == 0)
    {
        s32 variant = obj->param9C;

        obj->timer = gParamTable[variant].unk1C;
        obj->state = (void (*)(struct Actor *))obj_timer_down_idle7;
    }
}

/* Action 4: starts the action-4 pose and loads the timer from the param table. Param 0 and the other
 * variants stop their own song (0xD8 or 0xD9), clear slot 0x88, and hand over to action 5, which counts the timer down. */
void obj_tick_action4_timer(struct Actor *obj)
{
    obj_tick_counter_place(obj);
    if (obj->motionLeft == 0)
    {
        s32 paramIdx;

        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        paramIdx = obj->param9C;
        obj->timer = gParamTable[paramIdx].unk10;
        if (obj->param9C == 0)
        {
            sound_stop_song(0xD8);
            set_slot_value(0x88, -1);
        }
        else
        {
            sound_stop_song(0xD9);
            set_slot_value(0x88, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_timer_down_action5;
    }
}

/* Sets the wait mode (param9C) to 1 and moves the object on to base_moves_obj_wait_ready_place_sprite. Returns 1. */
s32 unknown_part_steps_08062044(struct Actor *obj)
{
    obj->param9C = 1;
    obj->state = (void (*)(struct Actor *))base_moves_obj_wait_ready_place_sprite;
    return 1;
}

/* Puts the object into wait variant 0 (param9C = 0) and hands it to base_moves_obj_wait_ready_place_sprite. Returns 1. */
s32 sub_08062058(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = (void (*)(struct Actor *))base_moves_obj_wait_ready_place_sprite;
    return 1;
}

/* Each frame: runs the placement counter, then counts the timer down. When it reaches zero, starts
   action 7 and waits for the index to reach zero (wait_for_index). */
void obj_timer_down_idle7(struct Actor *obj)
{
    s32 remaining;

    obj_tick_counter_place(obj);
    remaining = obj->timer;
    remaining--;
    obj->timer = remaining;
    if ((s16)remaining <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Once the pose has finished, counts the actor's timer down. When it runs out, starts action 5
   and moves the actor on to obj_begin_table_jump. */
void obj_timer_down_action5(struct Actor *obj)
{
    s32 timer;

    obj_tick_counter_place(obj);
    if (obj->sprite->flags.byte & 8)
    {
        timer = obj->timer;
        timer--;
        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_begin_table_jump;
        }
    }
}

/* Once the actor's pose has flag 8 set, it sets slots 0 and 0x88 to -1 and starts sprite action 3
   or 7 (by bit 0 of param9C) for 4 frames, then waits in obj_timer_action4_or_8. */
void obj_slot_notify_action(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        set_slot_value(0, -1);
        if (obj->paramA0 == 0)
        {
            set_slot_value(0x88, -1);
        }
        else
        {
            set_slot_value(0x88, -1);
        }
        switch (obj->param9C & 1)
        {
        case 0:
            sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
            obj->timer = 4;
            break;
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            obj->timer = 4;
            break;
        }
        obj->state = (void (*)(struct Actor *))obj_timer_action4_or_8;
    }
}

/* State: once the throw animation is done (pose flag 8), plays the throw effect, starts the
   follow-up action (5, or 9 when param9C is set) and spawns a projectile (kind 0x40CB, or 0x40CE
   when paramA0 is set) beside the actor. The projectile flies left in a straight line from where
   it starts towards a target picked by param9C: 0/1 the owner's part's target, 2/3/other the
   screen points (0x30, 0x30)/(0x30, 0x68)/(0x30, 0x98) (obj_update_scroll_left). The actor then
   waits for its animation to end (obj_action0_to_idle_b); a sound marks the throw. */
void obj_spawn_child_sprite(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.byte & 8)
    {
        set_slot_value(0, -1);
        effect_spawn_at(0xC7F, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        }
        /* spawned 0x11 px to the left and 0x13 px up, facing the way the actor faces */
        if (obj->paramA0 == 0)
        {
            shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40CB, obj->baseX / 0x100 - 0x11, obj->baseY / 0x100 + 2,
                             obj->baseZ / 0x100 + 0x13, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        }
        else
        {
            shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40CE, obj->baseX / 0x100 - 0x11, obj->baseY / 0x100,
                             obj->baseZ / 0x100 + 0x13, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        }
        obj->child = shot;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        copy_flags77_bits(obj, shot);
        shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        shot->anim = (const u8 *)(s32)obj->anim;
        shot->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->handler5C = 0;
        shot->handler60 = 0;
        shot->handler64 = 0;
        shot->drawGroup = 3;
        /* start point in pixels; targetX/Y become the flight vector (8.8 fixed point) */
        shot->dx = shot->baseX / 0x100;
        shot->dy = shot->baseY / 0x100;
        switch (obj->param9C)
        {
        case 0:
        case 1:
            shot->targetX = (obj->owner)->part->targetX + shot->dx * -0x100;
            shot->targetY = (obj->owner)->part->targetY + shot->dy * -0x100;
            break;
        case 2:
            shot->targetX = shot->dx * -0x100 + 0x3000;
            shot->targetY = shot->dy * -0x100 + 0x3000;
            break;
        case 3:
            shot->targetX = shot->dx * -0x100 + 0x3000;
            shot->targetY = 0x6800 + shot->dy * -0x100;
            break;
        default:
            shot->targetX = shot->dx * -0x100 + 0x3000;
            shot->targetY = 0x9800 + shot->dy * -0x100;
            break;
        }
        shot->state = (void (*)(struct Actor *))obj_update_scroll_left;
        obj->state = (void (*)(struct Actor *))obj_action0_to_idle_b;
        if (obj->paramA0 == 0)
        {
            set_slot_value(0x9C, -1);
        }
        else
        {
            set_slot_value(0x85, -1);
        }
    }
}

// Once the object's animation ends (pose flag 8): plays action 0xB and effect 0xC8E and
// throws a child object 0x40CC from 0x18 units above itself to the point (param9C, paramA0).
// The child flies along a parabola (obj_update_jump_arc): the flight lasts one frame per 0x80
// units of distance (0x100 when it is 0x3000 or more), and the arc peaks 0x1E (0x50) units high.
void obj_spawn_child_glide(struct Actor *obj)
{
    struct Actor *child;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 curve;
    s32 rounded;
    s32 half;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        effect_spawn_at(0xC8E, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40CC, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 0x18, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        copy_flags77_bits(obj, child);
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler5C = 0;
        child->handler60 = 0;
        child->handler64 = 0;
        child->drawGroup = 3;

        // Start (dx, dy, dh, whole units) and target (8.8 fixed point) of the flight.
        child->targetX = obj->param9C << 8;
        child->targetY = obj->paramA0 << 8;
        child->dx = child->baseX / 0x100;
        child->dy = child->baseY / 0x100;
        child->dh = child->baseZ / 0x100;
        dx = child->targetX - child->baseX;
        dy = child->targetY - child->baseY;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);

        // Height = peak - curve * (timer + 6 - duration / 2)^2, so curve = peak / half^2.
        if (dist <= 0x2FFF)
        {
            duration = dist / 0x80;
            half = duration / 2 - 5;
            curve = 0x1E00 / (half * half);
            child->targetZ = 0x1E;
        }
        else
        {
            rounded = dist;
            if (rounded < 0)
            {
                rounded += 0xFF;
            }
            duration = rounded >> 8;
            half = (((s32)(duration + ((u32)rounded >> 31))) >> 1) - 5;
            curve = 0x5000 / (half * half);
            child->targetZ = 0x50;
        }
        if (curve == 1)
        {
            curve = 2;
        }
        child->param9C = -curve;
        child->paramA0 = duration;
        child->paramA4 = dx;
        child->paramA8 = dy;
        child->timer = 0;
        child->state = (void (*)(struct Actor *))obj_update_jump_arc;
        obj->state = (void (*)(struct Actor *))obj_action0_then_spawn;
        set_slot_value(0x57, -1);
    }
}

// Waits until the object thrown by obj_spawn_child_glide is gone (obj->child is NULL again), then
// plays sound 0xAE and effect 0xC95 and spawns object 0x4011 with action 0xC where it landed
// (param9C, paramA0), facing the way obj's sprite does, as obj's new child. Goes on to wait_for_index.
void obj_spawn_child_when_none(struct Actor *obj)
{
    struct Actor *spawned;
    struct Actor *thrown;

    thrown = obj->child;
    if (thrown == 0)
    {
        set_slot_value(0xAE, -1);
        effect_spawn_at(0xC95, obj->param9C, obj->paramA0 + 2, obj->baseZ / 256, obj);
        spawned = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4011, obj->param9C, obj->paramA0, obj->baseZ,
                            ((u32)obj->sprite->mirror << 25) >> 31 /* unk11 bit 6: mirrored */, 1);
        sprite_set_action((struct SpriteObj *)spawned, 0xC, 0, 0);
        obj->child = spawned;
        ((struct Flags78Bits *)&spawned->flags78)->kind = 1;
        copy_flags77_bits(obj, spawned);
        spawned->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        spawned->owner = obj->owner;
        spawned->anim = (const u8 *)(s32)thrown; /* 0 */
        obj->timer = 1;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* One frame of the flight set up by obj_spawn_child_glide: x and y go linearly from the start
 * (dx, dy) by the distance (paramA4, paramA8) over paramA0 frames, the height follows the parabola
 * peak (targetH) + curve (param9C, negative) * (frame + 6 - paramA0 / 2)^2 above dh, and the pose's
 * unkC turns by 0x800. Once the height drops below 4 units, the timer is set to -1 and the object
 * is released. */
void obj_update_jump_arc(struct Actor *obj)
{
    s32 fromPeak;
    s32 drop;

    obj->sprite->rotation += 0x800;
    obj->posX = (obj->paramA4 * *(s16 *)&obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * *(s16 *)&obj->timer) / obj->paramA0 + (obj->dy << 8);
    fromPeak = *(s16 *)&obj->timer;
    fromPeak += 6;
    fromPeak -= obj->paramA0 / 2;
    drop = fromPeak * fromPeak;
    drop = obj->param9C * drop;
    obj->posZ = drop + (obj->targetZ << 8) + (obj->dh << 8);
    obj->timer++;
    if (obj->posZ <= 0x3FF)
    {
        obj->timer |= 0xFFFF;
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the pose's animation has played out (pose flag 8), plays action 0 and goes on to
 * obj_spawn_child_when_none, which spawns the child once the thrown object is gone. */
void obj_action0_then_spawn(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_spawn_child_when_none;
    }
}

/* One frame of a leftward scroll: advances the pose's counter, moves posX left by 2.5 pixels (0x280 in 8.8 fixed point), puts posY on the line through the object's target and dx/dy, and releases the object once it is off the left edge. */
void obj_update_scroll_left(struct Actor *obj)
{
    s32 newX;

    obj->sprite->rotation += 0x1600;
    newX = obj->posX;
    newX += -0x280;
    obj->posX = newX;
    obj->posY = ((newX - (obj->dx << 8)) * obj->targetY) / obj->targetX + (obj->dy << 8);
    if (newX < -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* While the object's pose has flag 8 set, plays sprite action 0 and moves it to wait_for_index. Same as obj_action0_to_idle. */
void obj_action0_to_idle_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Once the pose flag 8 is set, counts obj->timer down. When it runs out, the object plays action 4
 * (variant param9C == 0) or action 8 (variant 1) and goes on to obj_spawn_child_sprite. */
void obj_timer_action4_or_8(struct Actor *obj)
{
    s32 timer;

    if (obj->sprite->flags.byte & 8)
    {
        timer = obj->timer;
        timer--;
        obj->timer = timer;
        if ((s16)timer <= 0)
        {
            if ((obj->param9C & 1) == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            }
            obj->state = (void (*)(struct Actor *))obj_spawn_child_sprite;
        }
    }
}

/* Jump arc setup, variant a: param9C (the arc's height curve) goes up by 2, or to 2 when it is
 * already above 2. Then paramA0 (the arc's frames) is set to 1 and the object waits for its flag. */
s32 obj_bump_param_9c_a(struct Actor *obj)
{
    s32 *param = &obj->param9C;
    u32 value = *param;

    if (value > 2)
    {
        value = 2;
    }
    else
    {
        value += 2;
    }
    *param = value;
    obj->paramA0 = 1;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action_flag;
    return 1;
}

// Step: param9C is 0 when the owner part has no slot (slot -1), else 1. Then it arms
// paramA0 and moves the object on to obj_wait_ready_action_flag. Returns 1 (step done).
s32 obj_param_from_slot_a(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA0 = 1;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action_flag;
    return 1;
}

/* State entry: switches the object to obj_remove_child_idle, which removes its child once it is idle.
   Returns 1. */
s32 unknown_part_steps_080628f0(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_remove_child_idle;
    return 1;
}

/* Step: param9C is stepped to 2 if it is above 2, else up by 2, paramA0 is cleared, and the object
 * moves on to obj_wait_ready_action_flag. Returns 1 (step done). */
s32 obj_bump_param_9c_b(struct Actor *obj)
{
    s32 *param = &obj->param9C;
    u32 value = *param;

    if (value > 2)
    {
        value = 2;
    }
    else
    {
        value += 2;
    }
    *param = value;
    obj->paramA0 = 0;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action_flag;
    return 1;
}

/* Part step: hands the object over to obj_wait_ready_spawn_glide and reports 1 (done). */
s32 unknown_part_steps_08062928(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_ready_spawn_glide;
    return 1;
}

/* Sets param9C to 0 when the owner part has no link slot (slot == -1), otherwise to 1, clears
 * paramA0 and waits for the ready flag. Always returns 1. */
s32 obj_param_from_slot_b(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->paramA0 = 0;
    obj->state = (void (*)(struct Actor *))obj_wait_ready_action_flag;
    return 1;
}

/* Releases the child object if there is one, then switches obj to the wait_for_index state. */
void obj_remove_child_idle(struct Actor *obj)
{
    if (obj->child != NULL)
    {
        obj_release((struct PoolObj *)obj->child);
    }
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
}

/* Waits for the actor's child to be gone. While a child is still out, waits for it (wait_for_index).
 * Once the child is gone and the state machine is free, plays action 0xA and moves on to
 * obj_spawn_child_glide, which throws the next child. */
void obj_wait_ready_spawn_glide(struct Actor *obj)
{
    if (obj->child != NULL)
    {
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
    else if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_spawn_child_glide;
    }
}

/* Wait until the world is free, then pick the sprite action from bit 0 of param9C (action 6 when
   it is set, 2 when not) and move on to obj_slot_notify_action. Drops the child first. */
void obj_wait_ready_action_flag(struct Actor *obj)
{
    s32 flag;

    if (obj->child != NULL)
    {
        obj_release((struct PoolObj *)obj->child);
    }
    if (is_state_busy() == 0)
    {
        flag = obj->param9C & 1;
        switch (flag)
        {
        case 0:
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            break;
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            break;
        }
        obj->state = (void (*)(struct Actor *))obj_slot_notify_action;
    }
}


/* Once the current animation has finished (pose flag 8): joins the contact list, with
 * obj_release_link_idle (handler58) and obj_try_link_slot (handler60) as its callbacks, starts
 * moving to the owner's target point (its own height kept) at speed 0x199, plays action 9,
 * spawns effect 0xED2 at its base and starts sound 0x81. obj_wait_timer_sprite_notify then
 * repeats the effect until the move ends. */
void obj_begin_linked_wait(struct Actor *obj)
{
    struct ActorPart *ownerPart;
    u8 *flags;

    if (obj->sprite->flags.byte & 8)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))(s32 (*)(struct Actor *, u32))obj_release_link_idle;
        obj->handler60 = (void (*))(s32 (*))obj_try_link_slot;
        obj->targetX = (ownerPart = (obj->owner)->part)->targetX;
        obj->targetY = ownerPart->targetY;
        obj->targetZ = obj->baseZ;
        flags = &obj->flags;
        *flags |= 0x20;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        effect_spawn_at(0xED2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0;
        obj->state = (void (*)(struct Actor *))obj_wait_timer_sprite_notify;
        set_slot_value(0x81, -1);
    }
}



static inline void set_rebuild_flag(struct Actor *obj)
{
    u8 *flags = &obj->flags;

    *flags = *flags | 0x20;
}


/* Counts the object's wait timer up. Past 15 it spawns effect 0xED2 at the object's
   base and starts the count again. Object 0 also stops song 0x81, sets the timer to 8
   and moves to obj_timer_action_a_idle. */
void obj_wait_timer_sprite_notify(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer++;
    obj->timer = timer;
    if ((s16)timer > 15)
    {
        effect_spawn_at(0xED2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 0;
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        obj->timer = 8;
        obj->state = obj_timer_action_a_idle;
    }
}

/* Links obj to a slot through partner. If lookup_slot already finds one, that result is returned.
   Otherwise the song 0x81 is stopped and the contact action is resolved (0x13 when partner's part
   has a slot, 0x12 when it doesn't). obj then waits for its index and 0 is returned. */
u32 obj_try_link_slot(struct Actor *obj, struct Actor *partner)
{
    u32 found = lookup_slot(obj, partner);

    if (found != 0)
    {
        return found;
    }
    sound_stop_song(0x81);
    resolve_contact_action((struct PartnerObj *)partner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                           partner->part->slot != -1 ? 0x13 : 0x12);
    obj->state = (void (*)(struct Actor *))wait_for_index;
    return 0;
}

/* Releases the link to partner while the object is idle: stops song 0x81, clears the link (mode 0xFF)
 * and goes back to wait_for_index. Returns 0. */
u32 obj_release_link_idle(struct Actor *obj, struct Actor *partner)
{
    sound_stop_song(0x81);
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);
    obj->state = (void (*)(struct Actor *))wait_for_index;
    return 0;
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 0xA and goes back to
 * wait_for_index. */
void obj_timer_action_a_idle(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->state = (void (*)(struct Actor *))wait_for_index;
    }
}

/* Sets param9C to 0 when the owner part has no link slot (slot == -1), otherwise to 1, then waits
 * for the action-2 ready state in obj_wait_ready_action2_next. Always returns 1. */
u32 obj_param_from_slot_c(struct Actor *obj)
{
    if (obj->owner->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = obj_wait_ready_action2_next;
    return 1;
}

/* Waits until no state is busy (is_state_busy), then starts sprite action 2 (the ready pose) and moves
 * on to obj_action3_place_sprite. */
void obj_wait_ready_action2_next(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = obj_action3_place_sprite;
    }
}

/* Places the sprite once the object's pose is ready (flag 8): spawns the placement effect at its base,
 * plays sprite action 3, hands the object to obj_begin_move_fixed_x, and clears slot 0x127. */
void obj_action3_place_sprite(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        effect_spawn_at(0xE92, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->state = obj_begin_move_fixed_x;
        set_slot_value(0x127, -1);
    }
}

/* Starts a move to a fixed X target when the object's pose has flag 8:
 * sets the target (X 0x6800, Y from paramA0, height from baseH), starts the
 * motion and sprite action 4, and hands the object to obj_notify_action5_or_7. */
void obj_begin_move_fixed_x(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->targetX = 0x6800;
        obj->targetY = obj->paramA0 << 8;
        obj->targetZ = obj->baseZ;
        set_rebuild_flag(obj);
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->state = obj_notify_action5_or_7;
        set_slot_value(0x81, -1);
    }
}

/* Runs when the fixed-X move ends for the first object: stops song 0x81, plays sprite action 5 (or 7
   when param9C is set), and waits 4 frames in obj_timer_action6_or_8. */
void obj_notify_action5_or_7(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        }
        obj->timer = 4;
        obj->state = obj_timer_action6_or_8;
    }
}

/* While the pose has flag 8, counts the object's timer down. When it runs below zero, plays action 6
 * (or action 8 when param9C is set) and moves the object on to obj_begin_linked_wait. */
void obj_timer_action6_or_8(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) < 0)
        {
            if (obj->param9C == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            }
            obj->state = obj_begin_linked_wait;
        }
    }
}
