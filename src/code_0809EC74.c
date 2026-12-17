#include "global.h"
#include "ram_routines.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/companion_jump_land.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"


/* Advances the body's motion one step; once step_motion reports it has finished (returns 0), the body is released. */
void step_motion_or_remove(struct Actor *body)
{
    if ((u8)step_motion(body) == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Plays action 0xB on the body when its data's unk113 is 0, clears the sprite's mode bits (1-2) and
   leaves the body waiting in stop_anim_when_shown. */
void anim_b_then_wait(struct Actor *body)
{
    if (body->part->heldItem == 0)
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
        body->state = (void (*))(u32)(void *)stop_anim_when_shown;
    }
}

/* Part step: hands the body to spawn_hero_children, which spawns the hero's child objects. Returns 1 (step done). */
s32 part_step_spawn_hero_children(struct Actor *body)
{
    body->state = (void (*))(u32)(void *)spawn_hero_children;
    return 1;
}

/* Waits until the body's sprite is shown (flag 8), then starts idle action 0 (sprite arg -1) and clears
   the state. */
void stop_anim_when_shown(struct Actor *body)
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
void move_between_poses(struct Actor *body)
{
    struct Actor *partner = body->owner;
    struct ActorPart *data = partner->part;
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
            body->targetX = (first->targetX + second->targetX) / 2 + body->paramA4 * 0x100;
            body->targetY = (first->targetY + second->targetY) / 2 + 0x200;
        }
        else
        {
            body->targetX = first->body.baseX + body->paramA4 * 0x100;
            body->targetY = first->body.baseY + 0x200;
        }
    }
    else
    {
        body->targetX = second->body.baseX + body->paramA4 * 0x100;
        body->targetY = second->body.baseY + 0x200;
    }
    body->targetZ = partner->part->targetH;
    *((u8 *)body + 0x79) |= 0x20;
    body->motionSpeed = 0x600;
    body->motionStart = 0;
    start_motion((struct MotionObj *)body);
    sprite_set_action((struct SpriteObj *)body, 0xF, 0, 0);
    body->state = (void (*))(u32)(void *)start_timed_motion_if_free;
}

/* If the body's sprite has flag 8, spawns a child part that jumps toward the partner: the child
 * copies the body's callbacks and flags, its jump speed comes from the distance to the partner, and
 * the body is reset to idle with the child linked to it. */
void spawn_child_part(struct Actor *body)
{
    struct Sprite *spr = (struct Sprite *)body->sprite;
    struct Actor *child;
    struct Actor *partner;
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
        pose = (body->owner)->part->slot;
        minusOne = -1;
        art = 0x4063;
        if (pose == minusOne)
        {
            art--;
        }
        child = (struct Actor *)obj_spawn((struct PoolObj *)body->part, art,
                          body->baseX / 0x100 - 0xA,
                          body->baseY / 0x100,
                          body->baseZ / 0x100 + 0xD,
                          ((u32)spr->mirror << 25) >> 31, 1);
        body->child = child;
        ((struct Flags78Bits *)&child->flags78)->kind = 1;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)body)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)body)->bit5;
        child->state = (void (*))(u32)(void *)companion_jump_land_step_toward_partner;
        child->handler68 = (void *)on_arrive;
        child->handler54 = (void *)reset_to_counter_state;
        child->anim = (const u8 *)(u32)body->anim;
        obj_list_push_default((struct SpriteObj *)child);
        child->handler5C = (void *)contact_effect;
        child->handler60 = (void *)slot_contact_effect;
        child->param9C = body->param9C;
        child->paramA0 = body->paramA0;
        child->paramA4 = body->paramA4;
        child->paramA8 = body->paramA8;
        partner = body->owner;
        child->owner = partner;
        partnerData = partner->part;
        dx = (partnerData->targetX - child->baseX) / 4;
        dy = (partnerData->targetY - child->baseY) / 4;
        dz = (partnerData->targetH - child->baseZ + 0x800) / 4;
        distance = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy + dz * dz);
        child->dx = body->param9C;
        jumpDX = (s16)child->dx;
        span = jumpDX + (distance << 3);
        divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        child->dy = divide(-jumpDX * jumpDX + span / 2, span);
        set_slot_value(0x89, minusOne);
        sprite_set_action((struct SpriteObj *)body, 0x12, 0, 0);
        body->anim = 0;
        body->state = 0;
        body->handler68 = 0;
    }
}

/* One frame of a part's jump toward the partner's home spot: adds the acceleration jumpDY to the
   speed jumpDX and places the body that far (move_step) from its target position, in the direction
   of the partner's home spot seen from 0x500 above the data's position. Once the speed has come down
   to -unk9C (the launch speed, negated) it lands: the body inside the data (at +8) takes over unk6C,
   plays action 0x13 and waits in set_state_when_shown, and this part is released. */
void companion_jump_land_step_toward_partner(struct Actor *body)
{
    struct ActorPart *data = body->part;
    struct Actor *partner = body->owner;
    s16 *speed = &body->dx;
    s16 offsetX;
    s16 offsetY;
    s16 offsetZ;
    s32 aimHeight = 0x500;

    *speed += body->dy;
    move_step(&offsetX, &offsetY, &offsetZ,
              partner->part->targetX - data->body.baseX,
              partner->part->targetY - data->body.baseY,
              partner->part->targetH - (data->body.baseZ + aimHeight),
              *speed);
    body->posX = body->baseX + offsetX;
    body->posY = body->baseY + offsetY;
    body->posZ = body->baseZ + offsetZ;
    if (*speed <= -body->param9C)
    {
        struct Actor *owner = (struct Actor *)((u8 *)data + 8);

        owner->state = (void (*))(u32)(void *)set_state_when_shown;
        owner->handler68 = (void *)on_arrive;
        owner->anim = (const u8 *)(u32)body->anim;
        sprite_set_action((struct SpriteObj *)owner, 0x13, 0, 0);
        body->anim = 0;
        obj_release((struct PoolObj *)body);
    }
}
