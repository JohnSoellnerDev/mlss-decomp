#include "global.h"
#include "ram_routines.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/body.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/companion_jump_land.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"


/* Advances the body's motion one step; once step_motion reports it has finished (returns 0), the body is released. */
void step_motion_or_remove(struct Body *body)
{
    if ((u8)step_motion((struct Actor *)body) == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Plays action 0xB on the body when its data's unk113 is 0, clears the sprite's mode bits (1-2) and
   leaves the body waiting in stop_anim_when_shown. */
void anim_b_then_wait(struct Body *body)
{
    if (body->data->heldItem == 0)
    {
        s32 bits;
        s32 flags;
        struct Sprite *spr;

        sprite_set_action((struct SpriteObj *)body, 0xB, 0, 0);
        spr = (struct Sprite *)body->sprite;
        flags = spr->flags.byte;
        bits = -7;
        bits &= flags;
        spr->flags.byte = bits;
        body->state = (u32)(void *)stop_anim_when_shown;
    }
}

/* Part step: hands the body to spawn_hero_children, which spawns the hero's child objects. Returns 1 (step done). */
s32 part_step_spawn_hero_children(struct Body *body)
{
    body->state = (u32)(void *)spawn_hero_children;
    return 1;
}

/* Waits until the body's sprite is shown (flag 8), then starts idle action 0 (sprite arg -1) and clears
   the state. */
void stop_anim_when_shown(struct Body *body)
{
    if ((((struct Sprite *)body->sprite)->flags.byte & 8) != 0)
    {
        sprite_set_action((struct SpriteObj *)body, 0, -1, 0);
        body->state = 0;
    }
}

/* The partner's data is one of a pair (0x130 bytes apart). Sends the body (speed 0x600) to 2 below
   and unkA4 pixels beside the middle of the pair's home spots when both are filled, or to the one
   filled entry's position, at the partner's home height; then starts action 0xF and goes on with
   start_timed_motion_if_free. */
void move_between_poses(struct Body *body)
{
    struct Body *partner = body->partner;
    struct ActorPart *data = partner->data;
    struct ActorPart *second;
    struct ActorPart *first;

    if (data->slot == -1)
    {
        first = data;
        second = (struct ActorPart *)((u8 *)data + 0x130);
    }
    else if (data->slot == -2)
    {
        first = (struct ActorPart *)((u8 *)data - 0x130);
        second = data;
    }
    if (first->slot != 0)
    {
        if (second->slot != 0)
        {
            body->landX = (first->targetX + second->targetX) / 2 + body->unkA4 * 0x100;
            body->landY = (first->targetY + second->targetY) / 2 + 0x200;
        }
        else
        {
            body->landX = first->sub8.baseX + body->unkA4 * 0x100;
            body->landY = first->sub8.baseY + 0x200;
        }
    }
    else
    {
        body->landX = second->sub8.baseX + body->unkA4 * 0x100;
        body->landY = second->sub8.baseY + 0x200;
    }
    body->swing = partner->data->targetH;
    *((u8 *)body + 0x79) |= 0x20;
    body->speed = 0x600;
    body->rate = 0;
    start_motion((struct MotionObj *)body);
    sprite_set_action((struct SpriteObj *)body, 0xF, 0, 0);
    body->state = (u32)(void *)start_timed_motion_if_free;
}

/* If the body's sprite has flag 8, spawns a child part that jumps toward the partner: the child
 * copies the body's callbacks and flags, its jump speed comes from the distance to the partner, and
 * the body is reset to idle with the child linked to it. */
void spawn_child_part(struct Body *body)
{
    struct Sprite *spr = (struct Sprite *)body->sprite;
    struct Body *child;
    struct Body *partner;
    struct ActorPart *partnerData;
    s32 pose;
    s32 minusOne;
    s32 art;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 distance;
    s32 jumpDX;
    s32 span;
    s32 (*divide)(s32, s32);

    if ((spr->flags.byte & 8) != 0)
    {
        pose = body->partner->data->slot;
        minusOne = -1;
        art = 0x4063;
        if (pose == minusOne)
        {
            art--;
        }
        child = (struct Body *)obj_spawn((struct PoolObj *)body->data, art,
                          body->targetX / 0x100 - 0xA,
                          body->targetY / 0x100,
                          body->targetZ / 0x100 + 0xD,
                          ((u32)spr->mirror << 25) >> 31, 1);
        body->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)body)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)body)->bit5;
        child->state = (u32)(void *)companion_jump_land_step_toward_partner;
        child->unk68 = (void *)on_arrive;
        child->unk54 = (void *)reset_to_counter_state;
        child->unk6C = body->unk6C;
        obj_list_push_default((struct SpriteObj *)child);
        child->unk5C = (void *)contact_effect;
        child->unk60 = (void *)slot_contact_effect;
        child->unk9C = body->unk9C;
        child->unkA0 = body->unkA0;
        child->unkA4 = body->unkA4;
        child->unkA8 = body->unkA8;
        partner = body->partner;
        child->partner = partner;
        partnerData = partner->data;
        dx = (partnerData->targetX - child->targetX) / 4;
        dy = (partnerData->targetY - child->targetY) / 4;
        dz = (partnerData->targetH - child->targetZ + 0x800) / 4;
        distance = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
        child->timer = body->unk9C;
        jumpDX = (s16)child->timer;
        span = jumpDX + (distance << 3);
        divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        child->jumpDY = divide(-jumpDX * jumpDX + span / 2, span);
        set_slot_value(0x89, minusOne);
        sprite_set_action((struct SpriteObj *)body, 0x12, 0, 0);
        body->unk6C = 0;
        body->state = 0;
        body->unk68 = 0;
    }
}

/* One frame of a part's jump toward the partner's home spot: adds the acceleration jumpDY to the
   speed jumpDX and places the body that far (move_step) from its target position, in the direction
   of the partner's home spot seen from 0x500 above the data's position. Once the speed has come down
   to -unk9C (the launch speed, negated) it lands: the body inside the data (at +8) takes over unk6C,
   plays action 0x13 and waits in set_state_when_shown, and this part is released. */
void companion_jump_land_step_toward_partner(struct Body *body)
{
    struct ActorPart *data = body->data;
    struct Body *partner = body->partner;
    s16 *speed = &body->timer;
    s16 offsetX;
    s16 offsetY;
    s16 offsetZ;
    s32 aimHeight = 0x500;

    *speed += body->jumpDY;
    move_step(&offsetX, &offsetY, &offsetZ,
              partner->data->targetX - data->sub8.baseX,
              partner->data->targetY - data->sub8.baseY,
              partner->data->targetH - (data->sub8.baseZ + aimHeight),
              *speed);
    body->x = body->targetX + offsetX;
    body->y = body->targetY + offsetY;
    body->z = body->targetZ + offsetZ;
    if (*speed <= -body->unk9C)
    {
        struct Body *owner = (struct Body *)((u8 *)data + 8);

        owner->state = (u32)(void *)set_state_when_shown;
        owner->unk68 = (void *)on_arrive;
        owner->unk6C = body->unk6C;
        sprite_set_action((struct SpriteObj *)owner, 0x13, 0, 0);
        body->unk6C = 0;
        obj_release((struct PoolObj *)body);
    }
}
