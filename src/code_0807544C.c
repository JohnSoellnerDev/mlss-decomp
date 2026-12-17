#include "global.h"
#include "structs.h"
#include "struct/sprite.h"
#include "struct/obj_flags77.h"
#include "struct/actor_cands.h"
#include "struct/actor.h"
#include "struct/actor_cand.h"
#include "actor/actor_motion.h"
#include "actor/anim_sets.h"
#include "actor/place_steps.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"
#include "system/agb_main.h"
#include "struct/actor_part.h"
#include "actor/actor_inline.h"
#include "struct/world.h"
#include "actor/actor_candidates.h"

extern struct World *gWorld;

/* ActorPose.flags bit: the current animation has finished */
#define POSE_FLAG_ANIM_DONE 0x08


s32 mt19937_next(void);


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

    roll = (u32)mt19937_next() % 100;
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
