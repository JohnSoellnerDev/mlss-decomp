#include "global.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/body.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/companion_jump_land.h"
#include "actor/ellipse_group.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"


/* Hit from `attacker` on `target`: if query_contact reports a hit (0), the damage is
   (pow * 0.4 * powScale - defense * 0.2 * defScale) / 2, times the attacker's damageScale when that is
   above 1.0, and at least 1. It's dealt through apply_partner_effect at the attacker's position, and the
   target is stunned for 8 frames. Returns query_contact's result. */
s32 contact_effect(struct Body *target, struct Body *attacker, s32 arg)
{
    s32 contact = query_contact(target, attacker, arg);

    if (contact == 0)
    {
        struct ActorPart *attackerData = attacker->data;
        s32 damageScale = (u32)attackerData->damageScale;
        s32 pow = attackerData->power;
        u16 powScale = attackerData->powScale;
        struct ActorPart *targetData = target->data;
        s32 defense = targetData->defense;
        u16 defScale = targetData->defScale;
        s32 product;
        s32 damage;
        s32 defensePart;

        damage = pow * 0x66;
        product = damage * powScale;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage = product >> 8;
        defensePart = defense * 3;
        defensePart = defensePart + (defensePart << 4);
        product = defScale * defensePart;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage -= product >> 8;
        damage /= 2;
        if (damageScale > 0x100)
        {
            s32 scaled = damageScale * damage;

            damage = scaled;
            if (damage < 0)
            {
                scaled = damage + 0xFFFF;
            }
            damage = scaled >> 16;
        }
        else
        {
            s32 scaled = damage;

            if (damage < 0)
            {
                scaled += 0xFF;
            }
            damage = scaled >> 8;
        }
        if (damage <= 1)
        {
            damage = 1;
        }
        apply_partner_effect((struct PartnerObj *)attacker, (struct PartnerObj *)target, damage, 0, attacker->x / 0x100, attacker->z / 0x100, 0);
        reset_to_counter_state(target);
        target->stepLen = 8;
    }
    return contact;
}

/* Contact handler: when other hits body (lookup_slot returns 0), deals other's damage to body:
   (pow * 0.4 * powScale - defense * 0.2 * defScale) / 2, times other's damageScale when it's above
   1.0, at least 1. Then body goes back to its counter state for 8 frames. Returns lookup_slot's result. */
s32 slot_contact_effect(struct Body *body, struct Body *other)
{
    s32 slot = lookup_slot(body, other);

    if (slot == 0)
    {
        struct ActorPart *attacker = other->data;
        s32 damageScale = (u32)attacker->damageScale;
        s32 pow = attacker->power;
        u16 powScale = attacker->powScale;
        struct ActorPart *defender = body->data;
        s32 defense = defender->defense;
        u16 defScale = defender->defScale;
        s32 product;
        s32 damage;
                  s32 defensePart;

          damage = pow * 0x66;
          product = damage * powScale;
          if (product < 0)
          {
              product += 0xFF;
          }
          damage = product >> 8;
          defensePart = defense * 3;
          defensePart = defensePart + (defensePart << 4);
          product = defScale * defensePart;
        if (product < 0)
        {
            product += 0xFF;
        }
        damage -= product >> 8;
        damage /= 2;
        if (damageScale > 0x100)
        {
            s32 scaled = damageScale * damage;

            damage = scaled;
            if (damage < 0)
            {
                scaled = damage + 0xFFFF;
            }
            damage = scaled >> 16;
        }
        else
        {
            s32 scaled = damage;

            if (damage < 0)
            {
                scaled += 0xFF;
            }
            damage = scaled >> 8;
        }
        if (damage <= 1)
        {
            damage = 1;
        }
        apply_partner_effect((struct PartnerObj *)other, (struct PartnerObj *)body, damage, 0, other->x / 0x100, other->z / 0x100, 0);
        reset_to_counter_state(body);
        body->stepLen = 8;
    }
    return slot;
}

/* Counts body->counter down to zero. Once it is zero and the sprite is idle (state 0), the body
   gets its landing point from its group's position, starts its motion and turns into
   fall_step_then_remove. */
void counter_then_begin_motion(struct Body *body)
{
    u16 waitFrames = body->stepLen;

    if ((s16)body->stepLen != 0)
    {
        body->stepLen = waitFrames - 1;
    }
    else
    {
        u8 spriteState = ((struct Sprite *)body->sprite)->anim;

        if (spriteState == 0)
        {
            struct ActorPart *data = body->data;
            s32 flags;

            body->landX = data->sub8.baseX - 0xA00;
            body->landY = data->sub8.baseY;
            body->swing = data->sub8.baseZ + 0xD00;
            flags = body->flags;
            flags |= 0x20;
            body->flags = flags;
            body->speed = 0x400;
            body->rate = spriteState;
            start_motion((struct MotionObj *)body);
            body->jumpDY = data->sub8.baseZ + 0x680;
            body->speedZ = spriteState;
            body->state = (u32)(void *)fall_step_then_remove;
        }
    }
}

/* One frame of a falling body: its fall speed (unkB2) eases toward the target height and is added to posZ.
   Once the fall ends (unk80 is 0), the linked body (at body->data + 8) takes over with on_arrive and either
   shows its landing pose or stops, and this body is released. */
void fall_step_then_remove(struct Body *body)
{
    u16 *fallSpeed = &body->speedZ;
    s32 heightGap = body->jumpDY - body->targetZ;
    u32 pending;

    if (heightGap < 0)
    {
        heightGap += 7;
    }
    *fallSpeed = (heightGap >> 3) + *fallSpeed;
    body->z += (s16)*fallSpeed;
    pending = body->unk80;
    if (pending == 0)
    {
        struct Body *linked = (struct Body *)((u8 *)body->data + 8);

        linked->unk68 = (void *)on_arrive;
        linked->unk6C = body->unk6C;
        body->unk6C = pending;
        if (linked->data->hp != 0)
        {
            linked->state = (u32)(void *)set_state_when_shown;
            sprite_set_action((struct SpriteObj *)linked, 0x13, 0, 0);
        }
        else
        {
            obj_stop((struct Actor *)linked);
        }
        obj_release((struct PoolObj *)body);
    }
}

/* Clears the body's unk80, then sets it to wait out its counter before counter_then_begin_motion starts the motion. */
void reset_to_counter_state(struct Body *body)
{
    body->unk80 = 0;
    body->state = (u32)(void *)counter_then_begin_motion;
    body->stepLen = 0;
}

/* Once body's sprite has finished its animation (flag 8), body waits for its index. */
void set_state_when_shown(struct Body *body)
{
    if ((((struct Sprite *)body->sprite)->flags.byte & 8) != 0)
    {
        body->state = (u32)(void *)wait_for_index;
    }
}

/* When the body is free (unk80 == 0), starts a timed motion whose action mirrors the partner's
 * pose (0xF - pose), sets the counter from unkA0, switches the state to anim_by_partner_pose and
 * sets slot 0x62 to -1. */
void start_timed_motion_if_free(struct Body *body)
{
    if (body->unk80 == 0)
    {
        struct Body *partner = body->partner;

        body->stepLen = body->unkA0;
        motion_timed((struct Actor *)body, 0xF - partner->data->slot, 0);
        body->slot50 = (u32)(void *)anim_by_partner_pose;
        set_slot_value(0x62, -1);
    }
}

/* Step: switches the body to move_between_poses, which moves it to the spot between its partner's
 * two poses. Returns 1. */
s32 part_step_move_between_poses(struct Body *body)
{
    body->state = (u32)(void *)move_between_poses;
    return 1;
}

/* Plays action 0x14 or 0x15 on the body when its partner's pose is -1 or -2 (no other pose
   changes anything), then moves the body on to spawn_child_part. */
void anim_by_partner_pose(struct Body *body)
{
    struct Body *partner = body->partner;

    if (partner->data->slot == -1)
    {
        sprite_set_action((struct SpriteObj *)body, 0x14, 0, 0);
    }
    if (partner->data->slot == -2)
    {
        sprite_set_action((struct SpriteObj *)body, 0x15, 0, 0);
    }
    body->state = (u32)(void *)spawn_child_part;
}

// Picks where effect 0x2622 appears relative to the body (landX/Y/Z, in pixels) from its object
// type 0x4018-0x401E, then plays action 3 with sprite mode 1 and waits in anim4_with_effect_rate.
void anim_by_sprite_key(struct Body *body)
{
    struct Sprite *sprite = (struct Sprite *)body->sprite;
    /* object type: key16 with bank (b1E & 0xF) + 1 in bits 12-15 */
    u32 type = sprite->key16 | ((((u32)sprite->b1E << 28) >> 16) + 0x1000);
    s32 newFlags;
    s32 oldFlags;
    struct Sprite *spr;

    if (type == 0x4018)
    {
        body->landX = -1;
        body->landY = 1;
        body->swing = 0x18;
    }
    else if (type == 0x401A)
    {
        body->landX = -1;
        body->landY = 1;
        body->swing = 0x13;
    }
    else if (type == 0x401E)
    {
        body->landX = -3;
        body->landY = 1;
        body->swing = 0x13;
    }
    else if (type == 0x401D)
    {
        body->landX = -2;
        body->landY = 1;
        body->swing = 0x1A;
    }
    else if (type == 0x401C)
    {
        body->landX = -4;
        body->landY = 1;
        body->swing = 0x16;
    }
    else if (type == 0x4019)
    {
        body->landX = -3;
        body->landY = 1;
        body->swing = 0x16;
    }
    else if (type == 0x401B)
    {
        body->landX = -5;
        body->landY = 1;
        body->swing = 0x15;
    }
    sprite_set_action((struct SpriteObj *)body, 3, 0, 0);

    /* sprite mode (flags bits 1-2) = 1 */
    spr = (struct Sprite *)body->sprite;
    oldFlags = spr->flags.byte;
    newFlags = ~6;
    newFlags &= oldFlags;
    newFlags |= 2;
    spr->flags.byte = newFlags;
    body->state = (u32)(void *)anim4_with_effect_rate;
}
