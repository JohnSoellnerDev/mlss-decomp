/* Place-step actors: phase-based placements, approach and slide-fire states, random child
 * throws and placement moves. */

#include "global.h"
#include "struct/flags78_bits.h"
#include "struct/obj_flag_bits.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/actor_flags77_byte.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/actor_cands.h"
#include "struct/actor_cand.h"
#include "actor/actor_motion.h"
#include "actor/place_steps.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "structs.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "gfx/model_parts.h"
#include "menu/char_menu.h"
#include "actor/actor_inline.h"
#include "system/mt19937.h"
#include "globals.h"



/* State: every 8 frames spawns the phase's effect at the base (phase 0: 0x242B, phase 1: 0x2434,
   phase 2: both). Once the pose's animation has finished, counts targetX down; at 0 stops song
   0x6C, plays the phase's action (4, 8 or 0xC) and goes on to spawn_phase_child. */
void place_parts_by_phase_then_wait(struct Actor *obj)
{
    s32 timer;
    s32 wait;
    timer = obj->timer - 1;
    obj->timer = timer;
    if ((s16)timer <= 0) {
        if (obj->dx == 0 || obj->dx == 2) {
            effect_spawn_at(0x242B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        /* phase 1 or 2 */
        if ((u16)(obj->dx - 1) <= 1) {
            effect_spawn_at(0x2434, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 8;
    }
    if (obj->sprite->flags.byte & 8) {
        wait = obj->targetX - 1;
        obj->targetX = wait;
        if (wait <= 0) {
            sound_stop_song(0x6C);
            switch (obj->dx) {
            case 0:
                sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
                break;
            case 1:
                sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
                break;
            default:
                sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
                break;
            }
            obj->state = (void (*)(struct Actor *))(void (*))spawn_phase_child;
        }
    }
}

/*
 * Starts the pose of a phase-based placement: phase 0 or 2 spawns the first child (approach_then_place_a),
 * phase 1 or 2 spawns the second one (approach_then_place_b, chained in front of it), each with a dust
 * effect, a random 4-in-10 variant and a target at the matching slot.
 */
void spawn_phase_child(struct Actor *obj)
{
    struct Actor *first;
    struct Actor *second;
    struct Actor *child;

    if (obj->sprite->flags.byte & 8)
    {
        switch (obj->dx)
        {
        case 0:
            sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
            break;
        case 1:
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            break;
        default:
            sprite_set_action((struct SpriteObj *)obj, 13, 0, 0);
            break;
        }
        set_slot_value(0x119, -1);
        if (mt19937_next() % 10 < 4)
            obj->dy = 1;
        else
            obj->dy = 0;
        first = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
        second = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
        if (obj->dx == 0 || obj->dx == 2)
        {
            s32 heightBias;

            effect_spawn_at(0x23A9, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            heightBias = 0;
            if (obj->dy != 0)
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4053, obj->baseX / 0x100 - 0x1D, obj->baseY / 0x100 - 6,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 1;
            }
            else
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4051, obj->baseX / 0x100 - 0x1D, obj->baseY / 0x100 - 6,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 0;
                heightBias = 0xC00;
            }
            child->state = (void (*)(struct Actor *))(void (*))approach_then_place_a;
            obj->child = child;
            ((struct Flags78Bits *)&child->flags78)->kind = 1;
            child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
            child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
            child->handler68 = (void (*)(struct Actor *))(void (*))on_arrive;
            child->anim = (const u8 *)(s32)obj->anim;
            child->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)child);
            child->handler60 = (void (*))lookup_slot_place_finish;
            child->paramA0 = obj->param9C;
            child->targetX = obj->posX - 0x2000;
            child->targetY = first->part->targetY;
            child->targetZ = obj->posZ + heightBias;
            ((struct ObjFlagBits *)&child->flags)->switchA = 1;
            child->motionSpeed = child->paramA0;
            child->motionStart = 0;
            start_motion((struct MotionObj *)child);
            child->timer = 10;
        }
        if (obj->dx == 1 || obj->dx == 2)
        {
            s32 heightBias;

            effect_spawn_at(0x23B6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            heightBias = 0;
            if (obj->dy != 0)
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4054, obj->baseX / 0x100, obj->baseY / 0x100 + 3,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 1;
            }
            else
            {
                child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4052, obj->baseX / 0x100, obj->baseY / 0x100 + 3,
                                  obj->baseZ / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
                child->param9C = 0;
                heightBias = 0xC00;
            }
            child->state = (void (*)(struct Actor *))(void (*))approach_then_place_b;
            child->child = obj->child;
            obj->child = child;
            ((struct Flags78Bits *)&child->flags78)->kind = 1;
            child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
            child->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
            child->handler68 = (void (*)(struct Actor *))(void (*))on_arrive;
            child->anim = (const u8 *)(s32)obj->anim;
            child->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)child);
            child->handler60 = (void (*))lookup_slot_place_finish;
            child->paramA0 = obj->param9C;
            child->targetX = obj->posX - 0x3000;
            child->targetY = second->part->targetY;
            child->targetZ = obj->posZ + heightBias;
            ((struct ObjFlagBits *)&child->flags)->switchA = 1;
            child->motionSpeed = child->paramA0;
            child->motionStart = 0;
            start_motion((struct MotionObj *)child);
            child->timer = 10;
        }
        obj->state = (void (*)(struct Actor *))(void (*))stop_when_pose_active_d;
        set_slot_value(0x8C, -1);
    }
}

/* ActorPose.flags bit: the current animation has finished */
#define POSE_FLAG_ANIM_DONE 0x08


/* Actor state: in mode 0 (timer == 0) the sprite spins; every 10 frames a trail effect is spawned at the
   base position. Once index reaches 0, mode 0 goes on to slide off screen; any other mode starts a move
   to 0x20 px right of the owner's target, level with the second actor (gWorld->cand74), and then waits
   in place_then_wait_slide_a. */
void approach_then_place_a(struct Actor *obj)
{
    struct ActorCand *other;
    s32 index;
    s32 flags;

    if (obj->param9C == 0)
    {
        obj->sprite->rotation += 0x600;
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x23C3, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 12, obj);
        }
        else
        {
            effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 10;
    }
    index = obj->motionLeft;
    if (index == 0)
    {
        if (obj->param9C == 0)
        {
            obj->state = (void (*)(struct Actor *))slide_fire_then_finish;
        }
        else
        {
            other = (struct ActorCand *)gWorld->slots[HERO_SLOT_B];
            obj->targetX = (obj->owner)->part->targetX + 0x2000;
            obj->targetY = other->obj.part->targetY;
            obj->targetZ = obj->posZ;
            flags = obj->flags;
            flags |= 0x20;
            obj->flags = flags;
            obj->motionSpeed = obj->paramA0;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct Actor *))place_then_wait_slide_a;
        }
    }
}

/* Actor state after approach_then_place_a (mode 0): slides left by paramA0 a frame. In mode 0
   (timer == 0) the sprite spins; every 10 frames a trail effect is spawned at the base position
   (0x23C3 12 px lower in mode 0, else 0x23CC). Once it is 32 px past the left edge of the screen,
   song 0x8C is stopped and the actor is released. */
void slide_fire_then_finish(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->sprite->rotation += 0x400;
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x23C3, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 12, obj);
        }
        else
        {
            effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 10;
    }
    obj->posX -= obj->paramA0;
    if (obj->posX / 0x100 <= -32)
    {
        sound_stop_song(0x8C);
        obj_release((struct PoolObj *)obj);
    }
}

/* Actor state: in mode 0 (timer == 0) the sprite spins; every 10 frames a trail effect is spawned at the
   base position. Once index reaches 0, mode 0 goes on to slide off screen; any other mode starts a move
   to 0x20 px right of the owner's target, level with the first actor (gWorld->cand70), and then waits
   in place_then_wait_slide_b. */
void approach_then_place_b(struct Actor *obj)
{
    struct ActorCand *other;
    s32 index;
    s32 flags;

    if (obj->param9C == 0)
    {
        obj->sprite->rotation += 0x600;
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x23C3, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 12, obj);
        }
        else
        {
            effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 10;
    }
    index = obj->motionLeft;
    if (index == 0)
    {
        if (obj->param9C == 0)
        {
            obj->state = (void (*)(struct Actor *))slide_finish_then_fire;
        }
        else
        {
            other = (struct ActorCand *)gWorld->slots[HERO_SLOT_A];
            obj->targetX = (obj->owner)->part->targetX + 0x2000;
            obj->targetY = other->obj.part->targetY;
            obj->targetZ = obj->posZ;
            flags = obj->flags;
            flags |= 0x20;
            obj->flags = flags;
            obj->motionSpeed = obj->paramA0;
            obj->motionStart = index;
            start_motion((struct MotionObj *)obj);
            obj->state = (void (*)(struct Actor *))place_then_wait_slide_b;
        }
    }
}

/* Actor state after approach_then_place_b (mode 0), the twin of slide_fire_then_finish: slides left
   by paramA0 a frame. In mode 0 (timer == 0) the sprite spins; every 10 frames a trail effect is
   spawned at the base position (0x23C3 12 px lower in mode 0, else 0x23CC). Once it is 32 px past
   the left edge of the screen, the actor is released and song 0x8C is stopped. */
void slide_finish_then_fire(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->sprite->rotation += 0x400;
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        if (obj->param9C == 0)
        {
            effect_spawn_at(0x23C3, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 12, obj);
        }
        else
        {
            effect_spawn_at(0x23CC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 10;
    }
    obj->posX -= obj->paramA0;
    if (obj->posX / 0x100 <= -32)
    {
        obj_release((struct PoolObj *)obj);
        sound_stop_song(0x8C);
    }
}

void place_steps_spawn_random_child(struct Actor *obj)
{
    struct Actor *child;
    u8 roll;
    s32 kind;
    u8 idx;
    s32 dx;
    s32 dy;
    s32 x0;
    s32 y0;
    s32 sx;
    s32 sy;
    s32 y;
    s32 xStart;
    s32 px;
    s32 zero = 0;

    roll = mt19937_next() % 100;
    kind = 0;
    if (roll <= 9)
    {
        kind = 1;
    }
    else if (roll <= 0x45)
    {
        kind = 2;
    }

    x0 = obj->part->targetX - 0x3000;
    y0 = obj->part->targetY + 0x100;

    idx = mt19937_next() & 3;
    xStart = -0x4000;
    switch (idx)
    {
    case 0:
    case 1:
        dx = 0x3600;
        dy = 0x5C00;
        break;
    case 2:
    case 3:
        dx = 0x2800;
        dy = 0x7C00;
        break;
    default:
        dx = 0x3000;
        dy = 0x6C00;
        break;
    }

    sx = x0 - dx;
    sy = y0 - dy;
    y = y0 + ((x0 - xStart) * sy) / sx;

    switch (kind)
    {
    case 0:
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4188, xStart / 0x100, y / 0x100, 0, 0, 1);
        break;
    case 1:
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40B1, xStart / 0x100, y / 0x100, 0, 0, kind);
        break;
    default:
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4055, xStart / 0x100, y / 0x100, 0, 0, 1);
        break;
    }

    child->flags78 = (child->flags78 & 0x1F) | 0x20;
    child->child = obj->child;
    obj->child = child;
    copy_flags77_bits(obj, child);
    child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
    child->handler58 = (void (*))(s32 (*)(struct Actor *, u32))kind_place_or_finish;
    child->state = (void (*)(struct Actor *))slide_step_to_target;
    child->targetX = sx;
    child->targetY = sy;
    px = x0 / 0x100;
    *(s16 *)((u8 *)child + 0xAE) = (zero = 0, px);
    child->dy = y0 / 0x100;
    child->targetZ = 0x200;
    child->param9C = kind;
    child->sprite->rotation = child->paramA0 = zero;
    child->sprite->unk04 = child->sprite->scale = child->paramA4 = 0x100;
}

/*
 * State of a child spawned by place_steps_spawn_random_child: it hops along a
 * straight line (slope targetY / targetX) from its spawn X to the end point
 * (phase, linkB0), bouncing with vertical speed targetH under gravity. Kind 2
 * spins while it hops and bounces off a raised floor (height 8). Past the end
 * point it heads for its part's target and moves on to shrink_then_finish.
 */
void slide_step_to_target(struct Actor *obj)
{

    if (obj->param9C == 2)
    {
        obj->paramA0 += -0x600;
        obj->sprite->rotation = obj->paramA0;
    }
    obj->posX += 0x200;
    obj->posY = ((s32)obj->dy << 8) + ((((s32)obj->dx << 8) - obj->posX) * obj->targetY) / obj->targetX;
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x80;
    if (obj->param9C == 2)
    {
        if (obj->posZ <= 0x7FF)
        {
            obj->targetZ = 0x200;
            obj->posZ = 0x800;
        }
    }
    else if (obj->posZ < 0)
    {
        obj->targetZ = 0x200;
        obj->posZ = 0;
    }
    if (obj->posX > ((s32)obj->dx << 8))
    {
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY + 0x100;
        obj->targetZ = obj->part->targetH + 0x2000;
        ((struct ActorFlags79 *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))shrink_then_finish;
    }
}

/* The thrower's loop: while neither bro (gWorld->cand70/cand74) is busy (index 0), throws a random
 * item every 60 frames (targetH counts down to place_steps_spawn_random_child). Every 16 frames
 * (wait) it spawns effect 0x23D5 at its base. Each time its animation ends, targetX counts down the
 * loops left; when none are left, song 0x157 stops and it waits in child_gone_place_notify for
 * the last item to be gone. */
void periodic_spawn_step(struct Actor *obj)
{
    struct ActorCand *bro1;
    struct ActorCand *bro2;

    bro1 = (struct ActorCand *)gWorld->slots[HERO_SLOT_A];
    bro2 = (struct ActorCand *)gWorld->slots[HERO_SLOT_B];
    if (bro1->obj.motionLeft == 0 && bro2->obj.motionLeft == 0)
    {
        obj->targetZ--;
        if (obj->targetZ <= 0)
        {
            place_steps_spawn_random_child(obj);
            obj->targetZ = 60;
        }
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x23D5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 16;
    }
    if (obj->sprite->flags.byte & 8)
    {
        obj->targetX--;
        if (obj->targetX <= 0)
        {
            sound_stop_song(0x157);
            obj->state = (void (*)(struct Actor *))child_gone_place_notify;
        }
    }
}

/* For an actor whose pose has flag 8 set: adds 10 HP to its part's HP (capped at max), shows the gain as a
   popup at the actor's position, stores the new HP, plays idle action 0 and moves on to phase_wait_idle with
   phase 0x20. menu_cursor_pos does the capped add. */
void menu_cursor_place_step(struct Actor *obj)
{
    s32 newHp;
    s32 popupKind;

    if (obj->sprite->flags.byte & 8)
    {
        newHp = menu_cursor_pos(obj->part->hp, obj->part->maxHp, 0xA);
        popupKind = signed_byte_e4((struct PartObj *)obj->part);
        popup_digit_spawn(newHp - obj->part->hp, obj->baseX / 0x100, obj->baseY / 0x100, popupKind, 1);
        obj->part->hp = newHp;
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))phase_wait_idle;
        obj->dx = 0x20;
    }
}

/* Arrival handler of the items place_steps_spawn_random_child throws at its owner, by kind (timer):
 * kind 0 heals the owner by 5 HP (with a number popup and effect 0xF93), kind 1 tries the status of
 * anim_bit1_chance on it (chance 200, effect 0x2396); both are then released. Kind 2 hits the owner
 * instead (partner_link_update) and leaves the object list. */
s32 kind_place_or_finish(struct Actor *obj, struct Actor *owner)
{
    s32 newHp;
    s32 popupZ;

    switch (obj->param9C)
    {
    case 0:
        newHp = menu_cursor_pos(owner->part->hp, owner->part->maxHp, 5);
        popupZ = signed_byte_e4((struct PartObj *)owner->part);
        popup_digit_spawn(newHp - owner->part->hp, owner->baseX / 0x100, owner->baseY / 0x100, popupZ, 1);
        owner->part->hp = newHp;
        effect_spawn_at(0xF93, owner->baseX / 0x100, owner->baseY / 0x100, owner->baseZ / 0x100, owner);
        obj_release((struct PoolObj *)obj);
        return 1;
    case 1:
        anim_bit1_chance((struct AnimObj *)owner->part, 0xC8);
        effect_spawn_at(0x2396, owner->baseX / 0x100, owner->baseY / 0x100, owner->baseZ / 0x100, owner);
        obj_release((struct PoolObj *)obj);
        return 1;
    default:
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)owner, 0xFF);
        obj_list_remove((struct SpriteObj *)obj);
        return 0;
    }
}

/* For an actor whose pose has flag 8 set: plays action 3 and starts a move to its owner part's target
 * (28 px along x from it), then waits 8 frames before timer_place_then_fire takes over. */
void start_move_then_wait_slot(struct Actor *obj)
{

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x1C00;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH;
        ((struct ActorFlags79 *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->timer = 8;
        set_slot_value(0x58, -1);
        obj->state = (void (*)(struct Actor *))timer_place_then_fire;
    }
}

/* State during the move start_move_then_wait_slot starts: puffs effect 0x244B every 8 frames on the
 * way; on arrival it stops the travel sound 0x58, plays 0x12B, switches to action 4, spawns effect
 * 0x2454 and goes on to pose_action5_prep_then_effect. */
void timer_place_then_fire(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x244B, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 8;
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x58);
        set_slot_value(0x12B, -1);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        effect_spawn_at(0x2454, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))pose_action5_prep_then_effect;
    }
}

/*
 * Attacker state: each time the current animation ends, counts `wait` down; at 0 it strikes:
 * action 6, sound 0xAF, effect 0x2470 and a hitbox from offset row 0x183E. A hit
 * (unlink_then_step_64c8) or a counter (lookup_part_b_then_prep) decides what follows; otherwise it
 * goes on to pose_action7_place_then_move.
 */
void effect_timer_step(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            set_slot_value(0xAF, -1);
            effect_spawn_at(0x2470, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
            gEffectFollower = effect_from_table_obj(obj, 0x183E);
            obj->handler58 = (void (*))unlink_then_step_64c8;
            obj->handler60 = (void (*))lookup_part_b_then_prep;
            obj->state = (void (*)(struct Actor *))pose_action7_place_then_move;
        }
    }
}

/* For an actor whose pose has POSE_FLAG_ANIM_DONE set: plays action 8 and starts a fast move (speed 0x300)
 * to its part's target position, then waits 8 frames before timer_place_then_fire_b takes over. */
void pose_start_move_then_wait(struct Actor *obj)
{
    s32 flags;

    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        obj->timer = 8;
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        flags = obj->flags;
        flags |= 0x20;
        obj->flags = flags;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))timer_place_then_fire_b;
    }
}

/* State during the move pose_start_move_then_wait starts: leaves trail effect 0x2487 every 8 frames;
 * on arrival (index 0) it plays sound 0x12B (set_slot_value plays a song), switches to action 9,
 * spawns landing effect 0x2462 and waits for that animation to end (stop_when_pose_active_c). */
void timer_place_then_fire_b(struct Actor *obj)
{
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x2487, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->timer = 8;
    }
    if (obj->motionLeft == 0)
    {
        set_slot_value(0x12B, -1);
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        effect_spawn_at(0x2462, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = (void (*)(struct Actor *))stop_when_pose_active_c;
    }
}

/* Actor state: counts `wait` down. When it reaches 0 and `timer` is still running, it picks the next of the two
 * candidate actors (gWorld->actors[6] and [7], alternating, skipping one whose part has no hp) and starts a move
 * to that actor's target, 0x1C00 to the right, then goes on to timer_place_then_fire. When `timer` runs out it goes
 * on to pose_action7_place_then_move. */
void loop_targets_then_move(struct Actor *obj)
{
    s32 moveSpeed = 0x180;
    struct Actor *target;
    struct ActorCands *world;
    s32 *targetXPtr;
    s32 *targetYPtr;
    s32 *targetHPtr;
    u8 *flags;
    s16 *motionStartPtr;
    s16 *motionSpeedPtr;
    s32 *candToggle;
    u16 *waitPtr;
    s32 candIdx;
    s32 deadCand;
    s32 hp;

    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        obj->param9C--;
        if (obj->param9C <= 0)
        {
            obj->state = (void (*)(struct Actor *))pose_action7_place_then_move;
        }
        else
        {
            waitPtr = &obj->timer;
            targetXPtr = &obj->targetX;
            targetYPtr = &obj->targetY;
            targetHPtr = &obj->targetZ;
            flags = &obj->flags;
            motionSpeedPtr = &obj->motionSpeed;
            motionStartPtr = &obj->motionStart;
            candToggle = &obj->paramA8;
            do
            {
                world = (struct ActorCands *)gWorld;
                candIdx = (*candToggle + 1) & 1;
                *candToggle = candIdx;
                target = &((struct ActorCand *)world->actors[candIdx + 6])->obj;
                hp = target->part->hp;
                deadCand = 1;
                if (hp != 0)
                {
                    deadCand = 0;
                }
            } while (deadCand != 0);
            sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
            *targetXPtr = target->part->targetX + 0x1C00;
            *targetYPtr = target->part->targetY;
            *targetHPtr = target->part->targetH;
            *flags |= 0x20;
            *motionSpeedPtr = moveSpeed;
            *motionStartPtr = 0;
            start_motion((struct MotionObj *)obj);
            *waitPtr = 8;
            obj->state = (void (*)(struct Actor *))timer_place_then_fire;
        }
    }
}

struct PartnerObj;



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

/* Shrinks the object's pose a step at a time and releases the object once its index runs out.
   At timer 2, paramA0 drops by 0x600 and the pose's +0xC field takes the new value. While paramA4 is
   positive it drops by 8 each frame and is copied to the pose's +4 and +6 fields. */
void shrink_then_finish(struct Actor *obj)
{
    struct Sprite *pose;

    if (obj->param9C == 2)
    {
        obj->paramA0 += -0x600;
        obj->sprite->rotation = obj->paramA0;
    }
    if (obj->paramA4 > 0)
    {
        obj->paramA4 -= 8;
        pose = obj->sprite;
        pose->unk04 = pose->scale = obj->paramA4;
    }
    if (obj->motionLeft == 0)
    {
        obj_release((struct PoolObj *)obj);
    }
}

struct Actor;

/* ActorPose.flags: the current animation has finished. */
#define POSE_ANIM_DONE 0x08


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
s32 set_anim_phase2_step(struct Actor *obj)
{
    obj->dx = 2;
    obj->state = (void (*)(struct Actor *))set_anim_by_phase_a;
    return 1;
}

/* Starts the animation by phase 1 (phase = 1) and hands the object to set_anim_by_phase_a. Returns 1. */
s32 set_anim_phase1_step(struct Actor *obj)
{
    obj->dx = 1;
    obj->state = (void (*)(struct Actor *))set_anim_by_phase_a;
    return 1;
}

/* Sets the animation phase to 0 (its siblings set_anim_phase1_step and set_anim_phase2_step set 1 and 2) and moves
 * on to set_anim_by_phase_a. Returns 1 (done). */
s32 set_anim_phase0_step(struct Actor *obj)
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
