/* Jump actors: hops along an arc to a target and back, arc descent, fall to idle, and their
 * index-0 timers. */

#include "global.h"
#include "struct/actor.h"
#include "struct/obj_flags77.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "actor/jump.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"


/* The hop this actor flies in (height speed in targetH, gravity paramA8). On landing it
 * plays action 3 and walks at speed 0x180 to 48 px beside the owner's part, back on the ground
 * (baseH), with handlers obj_link_owner_then_wait / obj_query_part_then_idle; sound 0x81 plays while
 * obj_pick_random_target waits for it to arrive. */
void actor_fly_then_land_ext(struct Actor *obj)
{
    obj->posZ += obj->targetZ;    /* targetH: height speed while hopping */
    obj->targetZ -= obj->paramA8; /* gravity */
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + (48 << 8);
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        ((struct ActorFlags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_link_owner_then_wait;
        obj->handler5C = (void (*)(struct Actor *))obj_query_part_then_idle;
        obj->state = (void (*)(struct Actor *))obj_pick_random_target;
        set_slot_value(0x81, -1);
    }
}

/* When the pose has its flag 8 set, starts the next move of a counted run: heads for the owner's
 * part, then goes back to the random-target state while moves are left, else to the idle state. */
void actor_move_countdown_next(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        s32 movesLeft;

        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x3000;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        ((struct ActorFlags79Bits *)&obj->flags)->bit5 = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        movesLeft = obj->param9C - 1;
        obj->param9C = movesLeft;
        obj->state = (void (*)(struct Actor *))(movesLeft > 0 ? obj_pick_random_target : obj_index_zero_idle);
    }
}

/* Waits until the state system is free, then queues sound 0x55 and shows the actor picking up its
   child: variant 1 (param9C == 1) plays action 7 with effect 0x1D5A, the other plays action 9 with
   effect 0x1D6E, both at its base position. Then actor_spawn_child_4072 spawns the child. */
void actor_wait_ready_show_sprite(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        set_slot_value(0x55, -1);
        if (obj->param9C == 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
            effect_spawn_at(0x1D5A, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
            effect_spawn_at(0x1D6E, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->state = (void (*)(struct Actor *))actor_spawn_child_4072;
    }
}

/* Once the animation is done, plays action 4 (variant by param9C) and spawns the carried child
   (object 0x4072) at the actor's base position, set up like the actor (owner, link, facing),
   its param9C (hit flag) cleared. Then starts 3 hops toward the owner's part
   (actor_aim_and_count; targetX counts the hops left, targetY keeps the sprite variant). */
void actor_spawn_child_4072(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.byte & 8)
    {
        if (obj->param9C == 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
        }
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4072, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100,
                          ((struct PoseBits6 *)&obj->sprite->mirror)->bit6, 1);
        obj->child = child;
        ((struct ActorFlags79Bits *)&child->flags)->bit0 = 1;
        child->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        child->flags77.bits.unk77_5 = 0;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        child->drawGroup = obj->drawGroup;
        ((struct ActorFlags79Bits *)&child->flags)->bit3 = 0;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler58 = 0;
        child->handler60 = (void (*)(struct Actor *))obj_find_slot;
        child->state = 0;
        child->param9C = 0;
        /* hops left, sprite variant */
        obj->targetX = 3;
        obj->targetY = obj->param9C;
        obj->state = (void (*)(struct Actor *))actor_aim_and_count;
    }
}

/* Between hops toward the owner's part (targetX counts the hops left, targetY picks the sprite
   variant). If the child (0x4072) was hit (its param9C set), drops it and falls
   (jump_obj_fall_step). Otherwise, once the animation is done, plays action 5 and starts the next
   hop: actor_jump_to_target_a with more than one left, actor_jump_to_target_b with one, and with
   none a 40-frame arc of random height 0x30-0x3F straight to the owner's part (obj_jump_arc_land). */
void actor_aim_and_count(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->param9C != 0)
    {
        obj->param9C = 0x300;
        obj->paramA0 = 0x66;
        obj->state = (void (*)(struct Actor *))jump_obj_fall_step;
        obj_release((struct PoolObj *)child);
        return;
    }
    if (obj->sprite->flags.byte & 8)
    {
        s32 peak;
        s32 goalX;
        s32 goalY;
        s32 distX;
        s32 distY;
        s32 curve;

        if (obj->targetY == 1)
            sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
        if (obj->targetX > 1)
            obj->state = (void (*)(struct Actor *))actor_jump_to_target_a;
        else if (obj->targetX == 1)
            obj->state = (void (*)(struct Actor *))actor_jump_to_target_b;
        else
        {
            set_slot_value(0x30, -1);
            peak = (mt19937_next() & 0xF) + 0x30;
            obj->targetZ = peak;
            goalX = (obj->owner)->part->targetX;
            goalY = (obj->owner)->part->targetY;
            /* start point, whole pixels */
            obj->dx = obj->baseX / 0x100;
            obj->dy = obj->baseY / 0x100;
            distX = goalX - (obj->dx << 8);
            distY = goalY - (obj->dy << 8);
            ((s32 (*)(s32))gMathRoutines)(distX * distX + distY * distY); /* result unused */
            /* height = (t - 20)^2 * -curve + peak: 0 at both ends of the 40 frames */
            curve = (peak << 8) / 400;
            if (curve == 1)
                curve = 2;
            obj->param9C = -curve;
            obj->paramA0 = 0x28;
            obj->paramA4 = distX;
            obj->paramA8 = distY;
            obj->timer = 0;
            obj->state = (void (*)(struct Actor *))obj_jump_arc_land;
        }
    }
}

/* One of several hops toward the owner's part (targetX counts the hops left). If the child (0x4072)
   was hit (its param9C set), drops it and falls (jump_obj_fall_step). Otherwise starts a 40-frame
   arc (obj_jump_arc) of random height 0x30-0x3F that covers an even share of the x distance to
   16 px right of the owner's part, landing at a random y of 0x50-0x8F px. */
void actor_jump_to_target_a(struct Actor *obj)
{
    struct Actor *child = obj->child;
    s32 childHit = child->param9C;

    if (childHit != 0)
    {
        obj->param9C = 0x300;
        obj->paramA0 = 0x66;
        obj->state = (void (*)(struct Actor *))jump_obj_fall_step;
        obj_release((struct PoolObj *)child);
    }
    else
    {
        s32 hopX;
        s32 peak;
        s32 distX;
        s32 distY;
        s32 curve;
        s32 goalX;

        set_slot_value(0x30, -1);
        goalX = (obj->owner)->part->targetX + 0x1000;
        hopX = (obj->baseX - goalX) / (obj->targetX + 1);
        mt19937_next();
        peak = (mt19937_next() & 0xF) + 0x30;
        obj->targetZ = peak;
        distX = obj->baseX - hopX;
        {
            s32 landY = ((mt19937_next() & 0x3F) + 0x50) << 8;

            /* start point, whole pixels */
            obj->dx = obj->baseX / 0x100;
            obj->dy = obj->baseY / 0x100;
            obj->dh = obj->baseZ / 0x100;
            distX = distX - (obj->dx << 8);
            distY = landY - (obj->dy << 8);
        }
        ((s32 (*)(s32))gMathRoutines)(distX * distX + distY * distY); /* result unused */
        /* height = (t - 20)^2 * -curve + peak: 0 at both ends of the 40 frames */
        curve = (peak << 8) / 400;
        if (curve == 1)
            curve = 2;
        obj->param9C = -curve;
        obj->paramA0 = 0x28;
        obj->paramA4 = distX;
        obj->paramA8 = distY;
        obj->timer = childHit;
        obj->state = (void (*)(struct Actor *))obj_jump_arc;
    }
}

/* The last hop toward the owner's part. If the child (0x4072) was hit (its param9C set), drops
   it and falls (jump_obj_fall_step). Otherwise starts a 40-frame arc (obj_jump_arc) of random
   height 0x30-0x3F that lands 28 px right of the owner's part, on its y. */
void actor_jump_to_target_b(struct Actor *obj)
{
    struct Actor *child = obj->child;
    s32 childHit = child->param9C;

    if (childHit != 0)
    {
        obj->param9C = 0x300;
        obj->paramA0 = 0x66;
        obj->state = (void (*)(struct Actor *))jump_obj_fall_step;
        obj_release((struct PoolObj *)child);
    }
    else
    {
        s32 peak;
        s32 goalX;
        s32 goalY;
        s32 distX;
        s32 distY;
        s32 curve;

        set_slot_value(0x30, -1);
        peak = (mt19937_next() & 0xF) + 0x30;
        obj->targetZ = peak;
        goalX = (obj->owner)->part->targetX + 0x1C00;
        goalY = (obj->owner)->part->targetY;
        /* start point, whole pixels */
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        obj->dh = obj->baseZ / 0x100;
        distX = goalX - (obj->dx << 8);
        distY = goalY - (obj->dy << 8);
        ((s32 (*)(s32))gMathRoutines)(distX * distX + distY * distY); /* result unused */
        /* height = (t - 20)^2 * -curve + peak: 0 at both ends of the 40 frames */
        curve = (peak << 8) / 400;
        if (curve == 1)
            curve = 2;
        obj->param9C = -curve;
        obj->paramA0 = 0x28;
        obj->paramA4 = distX;
        obj->paramA8 = distY;
        obj->timer = childHit;
        obj->state = (void (*)(struct Actor *))obj_jump_arc;
    }
}

/* Moves a jumping actor along its arc toward the target, with the child it carries following it.
 * Once the child has been let go, the actor starts its fall instead. The pose changes at the apex
 * and again when the arc ends, and then the actor goes back to aiming. */
void obj_jump_arc(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->param9C != 0)
    {
        obj->param9C = 0x300;
        obj->paramA0 = 0x66;
        obj->state = (void (*)(struct Actor *))jump_obj_fall_step;
        obj_release((struct PoolObj *)child);
    }
    else
    {
        s32 arcX;
        s32 arcY;

        arcX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dx << 8);
        obj->posX = arcX;
        arcY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + ((s16)obj->dy << 8);
        obj->posY = arcY;
        {
            s32 fromPeak = (s16)obj->timer - obj->paramA0 / 2;

            obj->posZ = (fromPeak * fromPeak) * obj->param9C + (obj->targetZ << 8) + ((s16)obj->dh << 8);
        }
        child->posX = arcX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        obj->timer++;
        if ((s16)obj->timer == obj->paramA0 / 2)
        {
            register u32 variant asm("r2");

            if (obj->targetY == 1)
                variant = 0x2000;
            else
                variant = 0x204D;
            sprite_set_action((struct SpriteObj *)obj, 6, variant, 0);
            obj->sprite->flags.bits.mode = 1;
        }
        if ((s16)obj->timer > obj->paramA0)
        {
            if (obj->targetY == 1)
                sprite_set_action((struct SpriteObj *)obj, 4, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)obj, 4, 0x204D, 0);
            obj->targetX--;
            obj->posZ = 0;
            obj->state = (void (*)(struct Actor *))actor_aim_and_count;
        }
    }
}

/*
 * One frame of a jump arc. If the child was hit it drops away and the jump falls
 * (jump_obj_fall_step). Otherwise obj and its child move along the arc from the start point
 * to the target. At the apex the pose changes; past it, once obj is near its owner's part, the
 * child is released, obj lands on the part and goes back to obj_jump_setup.
 */
void obj_jump_arc_land(struct Actor *obj)
{
    struct Actor *child;
    s32 arcX;

    child = obj->child;
    if (child->param9C != 0)
    {
        obj->param9C = 0x300;
        obj->paramA0 = 0x66;
        obj->state = (void (*)(struct Actor *))jump_obj_fall_step;
        obj_release((struct PoolObj *)child);
    }
    else
    {
        arcX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
        obj->posX = arcX;
        obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
        obj->posZ = ((s16)obj->timer - obj->paramA0 / 2) * ((s16)obj->timer - obj->paramA0 / 2) * obj->param9C
            + (obj->targetZ << 8) + (obj->dh << 8);
        child->posX = arcX;
        child->posY = obj->posY;
        child->posZ = obj->posZ;
        obj->timer++;
        if ((s16)obj->timer == obj->paramA0 / 2)
        {
            register u32 variant asm("r2");

            if (obj->targetY == 1)
                variant = 0x2000;
            else
                variant = 0x204D;
            sprite_set_action((struct SpriteObj *)obj, 6, variant, 0);
            obj->sprite->flags.bits.mode = 1;
        }
        if ((s16)obj->timer > obj->paramA0 / 2 && obj->posZ < (obj->owner)->part->targetH + 0x1800)
        {
            register u32 variant asm("r2");

            obj_release((struct PoolObj *)obj->child);
            obj->timer = 10;
            obj->posY = (obj->owner)->part->targetY;
            obj->posX = (obj->owner)->part->targetX;
            if (obj->targetY == 1)
                variant = 0x2000;
            else
                variant = 0x204D;
            sprite_set_action((struct SpriteObj *)obj, 7, variant, 0);
            obj->sprite->flags.bits.mode = 1;
            obj->state = (void (*)(struct Actor *))obj_jump_setup;
        }
    }
}

/* Waits out obj->timer, then starts a jump from the object's base position to its part's target:
 * links to its owner, takes the jump pose (action 5), and sets up the parabola obj_jump_arc_fly
 * follows: apex 0x40 px high, 4 px of ground covered per frame, curvature chosen so the arc peaks
 * halfway (never 1, which is bumped to 2). */
void obj_jump_setup(struct Actor *obj)
{
    s32 timer = obj->timer;
    s32 targetX;
    s32 targetY;
    s32 spanX;
    s32 spanY;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;
    s32 apex;
    s32 sign;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
        if (obj->targetY == 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0x2000, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 5, 0x204D, 0);
        }
        apex = 0x40;
        obj->targetZ = apex;
        targetX = obj->part->targetX;
        targetY = obj->part->targetY;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        spanX = targetX - (obj->dx << 8);
        spanY = targetY - (obj->dy << 8);
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(spanX * spanX + spanY * spanY);
        if (dist < 0)
        {
            dist += 0x3FF;
        }
        /* 1/256 px -> frames at 4 px per frame */
        duration = dist >> 10;
        sign = (u32)dist >> 31;
        half = (duration + sign) >> 1;
        curve = (apex << 8) / (half * half);
        if (curve == 1)
        {
            curve = 2;
        }
        obj->param9C = -curve;
        obj->paramA0 = duration;
        obj->paramA4 = spanX;
        obj->paramA8 = spanY;
        obj->timer = 0;
        obj->state = (void (*)(struct Actor *))obj_jump_arc_fly;
    }
}

/* One frame of the jump set up by obj_jump_setup: moves obj (and its child with it) along a
 * parabola over paramA0 frames; at the apex it takes the falling pose (action 6), and when the
 * time is up it lands with action 8 and effect 0x1D82 (targetY == 1) or action 0xA and effect
 * 0x1D90 at its part's target, then waits in jump_obj_pose_active_idle. */
void obj_jump_arc_fly(struct Actor *obj)
{
    struct Actor *child;
    struct ActorPart *part;

    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
    obj->posZ = ((s16)obj->timer - obj->paramA0 / 2) * ((s16)obj->timer - obj->paramA0 / 2) * obj->param9C
        + (obj->targetZ << 8) + (obj->dh << 8);
    obj->timer++;
    child = obj->child;
    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posZ = obj->posZ;
    if ((s16)obj->timer == obj->paramA0 / 2)
    {
        register u32 animId asm("r2");

        if (obj->targetY == 1)
            animId = 0x2000;
        else
            animId = 0x204D;
        sprite_set_action((struct SpriteObj *)obj, 6, animId, 0);
        obj->sprite->flags.bits.mode = 1;
    }
    if ((s16)obj->timer > obj->paramA0)
    {
        if (obj->targetY == 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0x4071, 0);
            part = obj->part;
            effect_spawn_at(0x1D82, part->targetX / 256, part->targetY / 256, part->targetH / 256, obj);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0x4071, 0);
            part = obj->part;
            effect_spawn_at(0x1D90, part->targetX / 256, part->targetY / 256, part->targetH / 256, obj);
        }
        obj->state = (void (*)(struct Actor *))jump_obj_pose_active_idle;
    }
}

/* Knocked out of a hop (its child was hit): drifts right 0x133 a frame while the height follows
   the vertical speed (param9C) and the gravity (paramA0) slows it. On the ground: plays the
   landing action and effect for its sprite variant (targetY 1: Mario's, action 8 and effect
   0x1D82; otherwise Luigi's, action 0xA and effect 0x1D90) at its base position, then waits in
   obj_land_pose_link. */
void jump_obj_fall_step(struct Actor *obj)
{
    if (obj->posZ > 0)
    {
        obj->posX += 0x133;
        obj->posZ += obj->param9C;
        obj->param9C -= obj->paramA0;
    }
    else
    {
        obj->posZ = 0;
        if (obj->targetY == 1)
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
            effect_spawn_at(0x1D82, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
            effect_spawn_at(0x1D90, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->state = (void (*)(struct Actor *))obj_land_pose_link;
    }
}

/* Once the landed pose is ready (flag 8): links the object to its owner's contact (kind 0x13 when the
 * owner's part has a slot, else 0x12), plays sprite action 6, and waits for the index. */
void obj_land_pose_link(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        struct Actor *owner = obj->owner;

        resolve_contact_action((struct PartnerObj *)owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                               owner->part->slot != -1 ? 0x13 : 0x12);
        sprite_set_action((struct SpriteObj *)obj, 6, 0x4071, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Returns the slot lookup_slot finds for obj. If there is none, sets obj's param9C to 1 and returns 0. */
u32 obj_find_slot(struct Actor *obj, u32 slot)
{
    u32 found = lookup_slot(obj, slot);

    if (found != 0)
    {
        return found;
    }
    obj->param9C = 1;
    return 0;
}

/* Once the current animation has ended (pose flag 8), starts idle action 0 (sprite 0x4071) and
   moves on to wait_for_index. */
void jump_obj_pose_active_idle(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x4071, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Checks the object for contact with other (query_contact, kind). If something is found, returns it.
 * Otherwise the object waits for its index (wait_for_index) and returns 0. */
u32 obj_query_part_then_idle(struct Actor *obj, u32 other, u32 kind)
{
    u32 result = query_contact(obj, other, kind);

    if (result != 0)
    {
        return result;
    }
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    return 0;
}

/* Unlinks obj from its owner (partner_link_update mode 0xFF), then moves obj on to obj_index_zero_timer. */
u32 obj_link_owner_then_wait(struct Actor *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    obj->state = (void (*)(struct Actor *))obj_index_zero_timer;
    return 0;
}

/* Idle state for an object with index 0: once it has been picked, it switches its sprite to
 * action 6 and waits in wait_for_index. */
void obj_index_zero_idle(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Waiting state for the index-0 object: once it is picked, it starts a 12-frame timer and moves on
 * to obj_timer_effect_then_state. Other objects stay put. */
void obj_index_zero_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0xC;
        obj->state = (void (*)(struct Actor *))obj_timer_effect_then_state;
    }
}

/* For the index-0 object: stops song 0x81, picks a random target between paramA0 and paramA4
 * into paramA8, and moves on to obj_counter_motion_to_owner. */
void obj_pick_random_target(struct Actor *obj)
{
    s32 range;
    u32 roll;

    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        range = obj->paramA4 - obj->paramA0;
        roll = mt19937_next();
        obj->paramA8 = obj->paramA0 + roll % range;
        obj->state = (void (*)(struct Actor *))obj_counter_motion_to_owner;
    }
}

/* Records in param9C whether the owner's part holds a slot (1) or none (0, slot == -1), then moves the
 * object to actor_wait_ready_show_sprite. Always returns 1. */
u32 obj_check_owner_slot(struct Actor *obj)
{
    if ((obj->owner)->part->slot == -1)
    {
        obj->param9C = 0;
    }
    else
    {
        obj->param9C = 1;
    }
    obj->state = (void (*)(struct Actor *))actor_wait_ready_show_sprite;
    return 1;
}

/* First-run setup for a random step sequence: when param9C is unset, picks 1-4 (mt19937 & 3 + 1) and sets
   the 20 and 60 frame counters (paramA0, paramA4). Then the object waits in obj_wait_busy_then_state. */
u32 obj_init_random_steps(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = (mt19937_next() & 3) + 1;
        obj->paramA0 = 0x14;
        obj->paramA4 = 0x3C;
    }
    obj->state = (void (*)(struct Actor *))obj_wait_busy_then_state;
    return 1;
}

/* Counts the object's timer down one frame. When it runs out: sets action 5, spawns effect 0x1810
 * (kept in gEffectFollower), moves on to actor_move_countdown_next and queues sound 0xAF. */
void obj_timer_effect_then_state(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        gEffectFollower = effect_from_table_obj(obj, 0x1810);
        obj->state = (void (*)(struct Actor *))actor_move_countdown_next;
        set_slot_value(0xAF, -1);
    }
}

/* Counts down paramA8 each frame. When it runs out, the counter sprite switches to action 4 and
 * starts moving to a spot 0x1600 to the right of its owner's part target, at the owner's
 * target Y and its base height, then waits in obj_index_zero_timer. */
void obj_counter_motion_to_owner(struct Actor *obj)
{
    s32 timer = obj->paramA8;

    timer--;
    obj->paramA8 = timer;
    if (timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x1600;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_timer;
    }
}

/* Waits until the world is free (is_state_busy is 0), then starts the hop: sprite action 2, height speed 0x300
 * (targetH), gravity 0x66 (paramA8). The state then becomes actor_fly_then_land_ext. */
void obj_wait_busy_then_state(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->targetZ = 0x300;
        obj->paramA8 = 0x66;
        obj->state = (void (*)(struct Actor *))actor_fly_then_land_ext;
    }
}

/* Once the pose is active (flags & 8), starts the object's motion to its owner's part target, paramA4 px
 * to the side (<< 8 for 1/256 px), at height baseH and speed 0x200, then waits in obj_index_zero_random_wait.
 * Sound slot 0x81 is set to its current volume (-1) at the same time. */
void obj_pose_active_move_to_owner(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + (obj->paramA4 << 8);
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_random_wait;
        set_slot_value(0x81, -1);
    }
}

/* Counts the object's timer down; when it runs out, the object starts moving to its owner's part
 * (a 0x800 offset to the right), switches to action 5 and hands over to the idle state. */
void obj_timer_move_then_sprite(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->targetX = (obj->owner)->part->targetX + 0x800;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = obj->baseZ;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_link_other_then_idle;
        obj->handler5C = (void (*)(struct Actor *))obj_notify_lookup_part;
        obj->state = (void (*)(struct Actor *))obj_index_zero_slot_timer;
        set_slot_value(0x81, -1);
    }
}

/* Counts the timer down; when it runs out, plans a parabolic jump from the current position to the
   owner's part target: duration = horizontal distance / speed (param9C), height curve = baseH / duration^2,
   then hands over to obj_arc_descend and plays sound 0x111 (set_slot_value queues a song). */
void obj_timer_arc_setup(struct Actor *obj)
{
    s32 timer = obj->timer;
    s32 spanX;
    s32 spanY;
    s32 dist;
    s32 duration;
    s32 curve;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        obj->targetX = (obj->owner)->part->targetX;
        obj->targetY = (obj->owner)->part->targetY;
        obj->targetZ = (obj->owner)->part->targetH;
        obj->dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        obj->dh = obj->baseZ / 0x100;
        spanX = obj->targetX - (obj->dx << 8);
        spanY = obj->targetY - (obj->dy << 8);
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(spanX * spanX + spanY * spanY);
        duration = dist / obj->param9C;
        curve = obj->baseZ / (duration * duration);
        if (curve == 1)
        {
            curve = 2;
        }
        obj->param9C = curve;
        obj->paramA0 = duration;
        obj->paramA4 = spanX;
        obj->paramA8 = spanY;
        obj->timer = 0;
        *(u8 *)&obj->flags77.byte |= 0x40;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_link_owner_then_descend;
        obj->handler5C = (void (*)(struct Actor *))obj_lookup_part_then_wait;
        obj->state = (void (*)(struct Actor *))obj_arc_descend;
        set_slot_value(0x111, -1);
    }
}

/* Flies the arc obj_timer_arc_setup planned: x/y move linearly by (paramA4, paramA8) per paramA0
 * frames from (dx, dy), and the height is param9C * (t - paramA0)^2, so the object comes down on
 * the target at t = paramA0 and swings back up past it. After 2 * paramA0 frames it leaves the
 * update list, re-enters from x = 0x100 at its part's target y and height, moves (speed 0x180)
 * onto its part's target, stops sound 0x111 and waits in obj_index_zero_clear_state. */
void obj_arc_descend(struct Actor *obj)
{
    obj->posX = (obj->paramA4 * *(s16 *)&obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * *(s16 *)&obj->timer) / obj->paramA0 + (obj->dy << 8);
    obj->posZ = ((*(s16 *)&obj->timer - obj->paramA0) * (*(s16 *)&obj->timer - obj->paramA0)) * obj->param9C;
    obj->timer++;
    if (*(s16 *)&obj->timer > obj->paramA0 * 2)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->posX = 0x100 << 8;
        obj->posY = obj->part->targetY;
        obj->posZ = obj->part->targetH;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->targetX = obj->part->targetX;
        obj->targetY = obj->part->targetY;
        obj->targetZ = obj->part->targetH;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_clear_state;
        sound_stop_song(0x111);
    }
}

/* Stops song 0x111, then looks up the part for obj. If it is found, returns it. Otherwise the object
   falls to idle (obj_fall_to_idle) and 0 is returned. */
u32 obj_lookup_part_then_wait(struct Actor *obj, u32 a, u32 b)
{
    u32 result;

    sound_stop_song(0x111);
    result = lookup_part(obj, a, b);
    if (result != 0)
    {
        return result;
    }
    obj->state = (void (*)(struct Actor *))obj_fall_to_idle;
    return 0;
}

/* Links obj to its owner (partner_link_update mode 0xFF), then hands obj over to obj_arc_descend. */
u32 obj_link_owner_then_descend(struct Actor *obj)
{
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)obj->owner, 0xFF);
    obj->state = (void (*)(struct Actor *))obj_arc_descend;
    return 0;
}

/* Falls one step: lowers the object's height (posH) by 0x200 a frame. When it reaches the ground (0 or
   below) it lands at height 0 and moves to wait_for_index. */
void obj_fall_to_idle(struct Actor *obj)
{
    obj->posZ += -0x200;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* An object with index 0 stops: its sprite goes to action 0, and its state handler is cleared (0 stored as the state). */
void obj_index_zero_clear_state(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))index;
    }
}

/* Sets the object's state to obj_set_action2_then_state (plays sprite action 2 on the next step); returns 1. */
u32 step_goto_set_action2(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_set_action2_then_state;
    return 1;
}

/* Stops song 0x81, then returns the result of lookup_part for obj with the same a and b. */
u32 obj_notify_lookup_part(struct Actor *obj, u32 a, u32 b)
{
    sound_stop_song(0x81);
    return lookup_part(obj, a, b);
}

/* Stops the current song, links the partner to this object, then moves to wait_for_index. Always returns 0. */
u32 obj_link_other_then_idle(struct Actor *obj, struct Actor *partner)
{
    sound_stop_song(0x81);
    partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);
    obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    return 0;
}

/* For the index-0 object of a slot: stops the slot's song (0x81), then starts the 0xFF-frame countdown
   in obj_timer_action6_idle. */
void obj_index_zero_slot_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        obj->timer = 0xFF;
        obj->state = (void (*)(struct Actor *))obj_timer_action6_idle;
    }
}

/* For the object at index 0: stops song 0x81, switches to sprite action 4 and waits a random
   time, param9C plus a random amount below paramA0 frames, before obj_timer_move_then_sprite. */
void obj_index_zero_random_wait(struct Actor *obj)
{
    s32 minWait;
    u32 rnd;

    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        rnd = mt19937_next();
        minWait = obj->param9C;
        obj->timer = minWait + rnd % obj->paramA0;
        obj->state = (void (*)(struct Actor *))obj_timer_move_then_sprite;
    }
}

/* Part step that has nothing to do: always reports the step as done (returns 1). */
u32 jump_part_step_done(void)
{
    return 1;
}

/* Switches the jump object to its wait-until-ready state for action 2 (jump_obj_wait_ready_action2); returns 1. */
u32 step_goto_jump_action2_wait(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))jump_obj_wait_ready_action2;
    return 1;
}

/* Plays sprite action 2, then moves the object to obj_pose_active_move_to_base. */
void obj_set_action2_then_state(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_pose_active_move_to_base;
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 6 and goes back to wait_for_index. */
void obj_timer_action6_idle(struct Actor *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Waits until no state is busy (is_state_busy), then starts sprite action 2 (the ready pose) and moves
 * on to obj_pose_active_move_to_owner. */
void jump_obj_wait_ready_action2(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_pose_active_move_to_owner;
    }
}

/* If the pose's flag 0x08 is set, sends the actor back to its base position (plus 0x8000 in height)
 * with its own motion and then waits on a timer; the slot 0x112 sound is cleared on the way. */
void obj_pose_active_move_to_base(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ + 0x8000;
        *(u8 *)&obj->flags |= 0x20;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        obj->state = (void (*)(struct Actor *))obj_index_zero_timer30;
        set_slot_value(0x112, -1);
    }
}

/* For the lead object (index 0): starts a 30-frame timer and moves its state on to
 * obj_timer_arc_setup. Other indices do nothing. */
void obj_index_zero_timer30(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = (void (*)(struct Actor *))obj_timer_arc_setup;
    }
}
