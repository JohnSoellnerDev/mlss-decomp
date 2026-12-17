/* Cutscene-style tracked pair: both heroes are placed at the focus object and hero B's child
 * chain is linked. */

#include "global.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/sys.h"
#include "struct/hero_cc_bits.h"
#include "ram_routines.h"
#include "actor/owner_moves.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_tracked.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/hero_inline.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "structs.h"
#include "hero/object_states.h"

extern struct Sys gSys;

extern struct World *gWorld;
extern u8 *gParty;

/* Starts a hero pair like hero_pair_start: the pose value comes from the party entry of the body's pose
 * index, both hero bodies (A and B) share the partner and animation and get their counters and frame
 * scale reset, then the state moves to hero_pair_place_both_tracked. Schedules the partner's pose task. */
u32 hero_pair_start_with_pose(struct HeroBody *body)
{
    struct HeroData *data;
    u8 *record;
    struct HeroBody *hero_a_body;
    struct HeroBody *hero_b_body;
    struct HeroBody *partner;
    void *anim;

    record = gParty - ((((body->data->poseIndex << 4) - body->data->poseIndex) << 2) + 0x3C);
    data = body->data;
    data->poseValue = *(u16 *)(record + 0x2A);
    hero_a_body = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    hero_b_body->partner = partner;
    hero_a_body->partner = partner;
    anim = body->anim;
    hero_b_body->anim = anim;
    hero_a_body->anim = anim;
    partner->unk50 = 0;
    hero_b_body->unk50 = 0;
    hero_a_body->unk50 = 0;
    partner->frame = 0x100;
    hero_b_body->frame = 0x100;
    hero_a_body->frame = 0x100;
    body->state = hero_pair_place_both_tracked;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

struct PoseByte47
{
    u8 low6 : 6;
    u8 hi2 : 2;
} __attribute__((packed));

struct PoseByte49
{
    u32 low2 : 2;
    u32 high6 : 6;
} __attribute__((packed));

/*
 * Cutscene step: copies bit 0 of party flags 0x47 and 0x49 into world mode
 * bits 6-7, then sends hero A to (+0x40, +0x6E) and hero B to (+0x1E, +0x6E)
 * from the focus object's last position (speed 0x200), each with its walk
 * action (0x2002 with no pose, else 0x204F) and facing along its span.
 * Hero A's state ends and it rebuilds; the body goes on to hero_b_end_a.
 * Each hero is only touched while its mode is 2 or 4.
 */
void hero_pair_place_both_tracked(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    struct HeroSprite *sprite;
    struct HeroSpan *span;

    world->unk0E = 7;
    /* world mode bits 6-7 from the low bits of the party flags at 0x47 and 0x49 */
    gWorld->mode.bits.hi2 =
        (((struct PoseByte47 *)&gParty[0x47])->low6 & 1)
        + (((struct PoseByte49 *)&gParty[0x49])->high6 & 1) * 2;
    set_slot_value(0x53, -1);

    /* hero A */
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        place_targets((struct Actor *)body_a, (s16)obj_last_x(focus_obj()) + 0x40,
                      (s16)obj_last_y(focus_obj()) + 0x6E, 0, -1);
        set_motion_start((struct Actor *)body_a, 0x200);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        sprite = body_a->sprite;
        {
            s32 flip = 0;

            span = &body_a->span;
            if (span->a >= span->b)
                flip = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
        }
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = 0;
        enter_finish_rebuild((struct Actor *)body_a);
    }

    /* hero B */
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        place_targets((struct Actor *)body_b, (s16)obj_last_x(focus_obj()) + 0x1E,
                      (s16)obj_last_y(focus_obj()) + 0x6E, 0, -1);
        set_motion_start((struct Actor *)body_b, 0x200);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        sprite = body_b->sprite;
        {
            s32 flip = 0;

            span = &body_b->span;
            if (span->a >= span->b)
                flip = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
        }
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    body->state = (void (*)(struct HeroBody *))hero_b_end_a;
}

/* Step 16 of hero B, once hero A is free: if B is in one of its two walking modes (mode & 6 of 2 or 4)
   it restarts B's move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; this body then
   moves on to hero_b_spawn_child_chain. */
void hero_b_step16_when_a_free(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];

    if (hero_a->body.state == 0)
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            hero_b->body.handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            hero_b->body.progress = 0;
            ((struct HeroFlagBits *)&hero_b->body.flags)->active = 0;
        }
        body->state = hero_b_spawn_child_chain;
    }
}

/*
 * Cutscene step: waits until hero B's motion is done (flags bit 5, set by
 * state_stack_advance_progress), then sets slot 0x87, gives hero B action
 * 0x2055 and spawns two linked objects next to it: object 0x208B at
 * (+18 px, +14 px Z) drawn 3 below hero B, and a child of that with action
 * 0x20B9 another 16 px up in Z, drawn 2 above hero B. Hero B then starts a
 * new 120-frame motion and the body goes on to hero_b_step_window_d3c38.
 * Hero B is only touched while its mode is 2 or 4.
 */
void hero_b_spawn_child_chain(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *spawned;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x87, -1);
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2055, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }

        /* first object: beside hero B, drawn just behind it (positions are 8.8 fixed point) */
        spawned = (struct HeroBody *)obj_spawn_linked((struct PoolObj *)body_b, 0x208B, (struct PoolObj *)0);
        spawned->flags |= 4;
        spawned->sprite->unkE = body_b->sprite->unkE - 3;
        spawned->flags |= 1;
        spawned->posX += 0x1200;
        spawned->posZ += 0xE00;

        /* second object, linked to the first: drawn just in front of hero B */
        spawned = (struct HeroBody *)obj_spawn_linked((struct PoolObj *)spawned, 0, (struct PoolObj *)0);
        sprite_set_action((struct SpriteObj *)spawned, 0, 0x20B9, 0);
        spawned->posZ += 0x1000;
        ((struct HeroSpriteBits *)&spawned->sprite->flags)->mode = 0;
        spawned->flags |= 4;
        spawned->sprite->unkE = body_b->sprite->unkE + 2;
        {
            s32 flags = spawned->flags;
            spawned->flags = 1 | flags;
        }

        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x78);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_b_step_window_d3c38;
    }
}

/* Hero B steps through the window: frame and layer values when the progress passes the first mark,
   a body part and pose on the B key, the timer mode at the end of the step, then the child sprite,
   the release of the child chain and the walk back to hero A. */
void hero_b_step_window_d3c38(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 stepMark;
    s32 stepEnd;
    s32 rate;
    s32 leadStep;
    s32 windowLo;
    s32 timerMode;
    u32 modeBits;
    void (*fn)(struct HeroBody *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    stepMark = 0x4000;
    stepEnd = 0x4000;
    state_stack_advance_progress((struct Actor *)body_b);
    rate = (s16)body_b->handle;
    leadStep = stepMark - rate * 30;
    stepMark -= ((((rate << 1) + rate) << 2) + rate) << 1;
    windowLo = stepMark;

    if (body_b->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }

    if ((body_b->unkAE >> 12) != 0)
        goto finish;

    if (step_reached(body_b, leadStep))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_50(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, stepMark, stepEnd))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0, -0x28, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(3, body_b, 0, -0x3C);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->unkAE >> 12) != 0)
        goto finish;

    if (step_reached(body_b, stepEnd))
    {
        world_mode_set_bit5();
        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto finish;
    }

    if (body_b->progress > stepEnd)
        goto finish;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto finish;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto finish;

    body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0, -0x3C);

finish:
    timerMode = body_b->unkAE >> 12;
    if (timerMode != 0 && step_in_window(body_b, windowLo, stepEnd) && timerMode > 1)
    {
        body_b->unkAE &= 0xFFF;
        fn = hero_b_child_align_finish;
        body->state = fn;
        fn(body);
        return;
    }

    if (step_reached(body_b, stepMark))
    {
        set_slot_value(0x156, -1);
        if ((body_b->child->mode & 6) == 2 || (body_b->child->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 1, 0x208B, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 1;
        }
    }

    if ((body_b->unkAE >> 12) == 1)
        ((struct HeroFlagBits *)&body_b->flags)->active = 1;

    if ((body_b->flags & 0x20) == 0)
        return;

    obj_release((struct PoolObj *)body_b->child->child);
    obj_release((struct PoolObj *)body_b->child);
    set_slot_value(0x9B, -1);
    modeBits = body_b->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 3, 0x2055, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    modeBits = body_b->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        place_targets((struct Actor *)body_b, body_a->targetX / 0x100 + body_a->ofsX - 0x14, body_a->targetY / 0x100 + body_a->ofsY, 0, -1);
        set_motion_start((struct Actor *)body_b, 0x200);
    }
    body->state = hero_pair_anim_place_b_at_partner;
}



/* Hero pair state: steps hero B's motion and, once it has finished (flag 0x20), gives hero A action
   0x2037 and hero B action 0x2055, sends hero B (speed 0x200) to 10 pixels left of the partner's
   target position plus its offset, and moves on to hero_b_link_partner_step16. */
void hero_pair_anim_place_b_at_partner(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s32 x;
    s32 y;

    step_motion((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2037, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 4, 0x2055, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            /* partner's target position is 8.8 fixed point */
            x = partner->targetX / 0x100 + partner->ofsX - 10;
            y = partner->targetY / 0x100 + partner->ofsY;
            place_targets((struct Actor *)body_b, x, y, 0, -1);
            set_motion_start((struct Actor *)body_b, 0x200);
        }
        body->state = hero_b_link_partner_step16;
    }
}

/*
 * Hero pair state: steps hero B's motion and moves hero A along by the same
 * amount. Once B's motion has finished (flag 0x20) it clears slot 0x63, resets
 * B's scale, starts contact action 0x0801808D with the partner, spawns effect
 * 0x6C4 at the partner when it still has HP (or flag 2), restarts B's progress
 * at rate 0x4000 / 16 (mode 2 or 4 only) and moves on to
 * hero_pair_place_both_finish_adv.
 */
void hero_b_link_partner_step16(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    struct HeroData *data;
    s32 fixedX;
    s32 fixedY;
    s32 x;
    s32 y;

    step_motion((struct Actor *)body_b);
    body_a->posX += body_b->posX - body_b->targetX;
    body_a->posY += body_b->posY - body_b->targetY;
    body_a->posZ += body_b->posZ - body_b->targetZ;
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x0801808D);
        body_b->count = body_b->count + 1;
        data = partner->data;
        if (data->unkF6 > 0 || (data->flags111 & 2) != 0)
        {
            /* partner's target position, 8.8 fixed point, plus its offset */
            fixedX = partner->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = (fixedX >> 8) + partner->ofsX;
            fixedY = partner->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = (fixedY >> 8) + partner->ofsY;
            effect_spawn_at(0x6C4, x, y, 0, (struct ActorObj *)partner);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_pair_place_both_finish_adv;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished (flag 0x20), clears slot 0x53
 * and, for hero A and then hero B (each only in mode 2 or 4), sends the hero to its data's target
 * position (8.8 fixed point, speed 0x400), sets the standing action (0x2002, or 0x204F when it has
 * a pose), faces it along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_both_finish_adv(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x53, -1);

        /* hero A */
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            data = body_a->data;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = fixedX >> 8;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = fixedY >> 8;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = fixedH >> 8;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &body_a->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }

        /* hero B */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            data = body_b->data;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = fixedX >> 8;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = fixedY >> 8;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = fixedH >> 8;
            place_targets((struct Actor *)body_b, x, y, h, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &body_b->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* Last step of hero B's child alignment: releases the child's own child, copies hero B's position onto its
   child, switches hero B to action 1 (0x2066) when its mode is 2 or 4, switches the child to action 1 (0x2095)
   if it has one, and moves on to hero_b_place_at_a_height. */
void hero_b_child_align_finish(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    obj_release((struct PoolObj *)body_b->child->child);
    body_b->child->posX = body_b->posX;
    body_b->child->posY = body_b->posY;
    body_b->child->posZ = body_b->posZ;
    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 1, 0x2066, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (body_b->child != 0)
    {
        sprite_set_action((struct SpriteObj *)body_b->child, 1, 0x2095, 0);
        ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
    }
    body->state = hero_b_place_at_a_height;
}

/* Body state: once hero B's sprite animation is done (sprite flag 8), switch B (and the object
 * it carries) to the next action and send B onto hero A: aim at A's position (12 below its
 * offset Z) with a jump as high as the top of A's frame, then go on with
 * hero_b_step_keys_d4a18. */
void hero_b_place_at_a_height(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 fixedX;
    s32 fixedY;
    s32 fixedZ;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    if ((body_b->sprite->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 2, 0x2066, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (body_b->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 2, 0x2095, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            /* A's position in pixels (24.8 fixed point, rounded towards 0) */
            fixedX = body_a->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = (fixedX >> 8) + body_a->ofsX;
            fixedY = body_a->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = (fixedY >> 8) + body_a->ofsY;
            z = body_a->targetZ;
            if (z < 0)
                z += 0xFF;
            z = z >> 8;
            z = z + body_a->ofsZ;
            z = z - 12;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            if ((u8 *)body_a == (u8 *)body_a->data + 8)
                height = body_a->ofsZ;
            else
            {
                find_frame_entry((struct FrameObj *)body_a, 0);
                height = body_a->unk47;
            }
            fixedZ = body_a->targetZ;
            if (fixedZ < 0)
                fixedZ += 0xFF;
            height = height + (fixedZ >> 8);
            height = height + MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x400, (height * height) / 64 + 0x20);
            body_b->height = height;
            set_motion_offsets((struct Actor *)body_b, 0x400);
        }
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_b_step_keys_d4a18;
    }
}


/* Per frame while hero B is in its key-driven phase: steps B, moves its child body along with it, and
 * when world mode bits 6-7 are set, watches two step marks 26 steps before B's end. At the first mark it
 * draws the frames and, for the matching mode (0x80 or 0x40), places hero A's body part. The A key (or
 * the B key pair) sets a pose on hero A and flags B's timer; reaching the end moves B on to
 * hero_b_window_d5114. The top 4 bits of body->timer hold the phase; a phase above 1 hands over to
 * hero_a_mode_place_finish. */
void hero_b_step_keys_d4a18(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    struct HeroBody *child;
    s32 end;
    s32 rate;
    s32 lead_part;
    s32 lead;
    u32 side_mode;
    void (*fn)(struct HeroBody *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    end = 0x4000;
    step_motion((struct Actor *)body_b);
    child = body_b->child;
    child->posX = body_b->posX;
    child->posY = body_b->posY;
    child->posZ = body_b->posZ;

    if ((gWorld->mode.byte & 0xC0) == 0)
        goto finish;

    rate = (s16)body_b->handle;
    /* both marks lie 26 steps before the end of the step */
    lead = 0x4000 + rate * -26;
    lead_part = 0x4000 + rate * -26;
    end -= rate * 14;

    if (body_b->progress < end)
    {
        ((struct HeroActiveBits *)&body_b->flags)->active = 0;
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if ((gWorld->mode.byte & 0xC0) != 0 && step_reached(body_b, lead))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, lead_part, end))
    {
        side_mode = gWorld->mode.byte & 0xC0;
        if (side_mode == 0x80)
            set_body_part((struct SpriteObj *)body_a, 1, -22, 0, 0);
        else if (side_mode == 0x40)
            set_body_part((struct SpriteObj *)body_a, 0xFF000000, -22, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(7, body_a, 8, -0x28);
            obj_free_parts((struct SpriteObj *)body_a);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, end))
    {
        world_mode_set_bit4();
        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        goto after_zero;
    }

    if (body_b->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, 8, -0x28);

after_zero:
    {
        s32 timer_mode = body_b->unkAE >> 12;
        if (timer_mode != 0 && step_in_window(body_b, lead, end) && timer_mode > 1)
        {
            body_b->unkAE &= 0xFFF;
            fn = hero_a_mode_place_finish;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (!step_reached(body_b, end))
        return;

finish:
    body_b->unkAE &= 0xFFF;
    body->state = hero_b_window_d5114;
}


/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* Hero B moves in its window: its child follows its position and the step's progress advances. The B
   key sets the top nibble of its timer (a pending command, low 12 bits kept), and a pending command
   above 1 hands over to hero_b_fx_place_tracked. While hero B is below hero A's height its sprite scale
   follows the height gap. Once its step flag (0x20) is set, the sprites take their actions, hero B is
   placed at the partner's target, and it moves on to hero_b_link_partner_after_a. */
void hero_b_window_d5114(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    struct HeroBody *child;
    s32 stepEnd;
    s32 rate;
    s32 leadStep;
    s32 windowLo;
    s32 windowMid;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    s32 height;
    void (*fn)(struct HeroBody *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    stepEnd = 0x4000;
    step_motion((struct Actor *)body_b);
    child = body_b->child;
    child->posX = body_b->posX;
    child->posY = body_b->posY;
    child->posZ = body_b->posZ;
    rate = (s16)body_b->handle;
    leadStep = stepEnd - (rate << 3);
    windowLo = stepEnd - (rate << 2);
    windowMid = stepEnd - (rate << 2);
    stepEnd += rate << 3;

    if (body_b->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, leadStep))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, windowLo, stepEnd))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, stepEnd))
    {
        world_mode_set_bit5();
        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_b->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timerMode = body_b->unkAE >> 12;
        if (timerMode != 0 && step_in_window(body_b, windowMid, stepEnd) && timerMode > 1)
        {
            body_b->unkAE &= 0xFFF;
            fn = hero_b_fx_place_tracked;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (body_b->posZ < body_b->targetZ && body_b->posZ < body_a->posZ + (body_a->ofsZ << 8))
    {
        if ((s16)body_a->sprite->scale == 0x100)
        {
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action((struct SpriteObj *)body_b, 3, 0x2066, 0);
                ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
            }
            if (body_b->child != 0)
            {
                sprite_set_action((struct SpriteObj *)body_b->child, 3, 0x2095, 0);
                ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
            }
            if (HERO_MODE_ACTIVE(body_a->mode))
            {
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2037, 0);
                ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
            }
        }
        body_a->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body_b->posZ, body_a->posZ / 0x100 + body_a->ofsZ);
    }

    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 4, 0x2066, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (body_b->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 4, 0x2095, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
        }
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 1;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            targetX = partner->targetX / 0x100 + partner->ofsX - 0x10;
            targetY = partner->targetY / 0x100 + partner->ofsY;
            targetZ = partner->targetZ / 0x100 + partner->ofsZ;
            place_targets((struct Actor *)body_b, targetX, targetY, targetZ, -1);
            if ((u8 *)partner == (u8 *)partner->data + 8)
            {
                height = partner->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)partner, 0);
                height = partner->unk47;
            }
            height += partner->targetZ / 0x100;
            height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x400, height * height / 0x40 + 0x20);
            body_b->height = height;
            set_motion_offsets((struct Actor *)body_b, 0x500);
        }
        body->state = hero_b_link_partner_after_a;
    }
}

/* HeroSprite.flags bit set when the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8


// Moves hero B (carrying its child object along) while hero A's sprite grows back to full size;
// once A is full size it returns to its idle action. When B's motion ends, B drops the child,
// plays sound 0x55 and hits the partner (effect 0x6C4 on it if it shows damage), then B and the
// child take action 5 and the owner goes on to hero_b_place_at_target_h.
void hero_b_link_partner_after_a(struct HeroBody *owner)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = owner->partner;

    step_motion((struct Actor *)body_b);
    body_b->child->posX = body_b->posX;
    body_b->child->posY = body_b->posY;
    body_b->child->posZ = body_b->posZ;

    // Grow A's sprite by 1/16 per frame up to 0x100 (full size).
    {
        u16 scale = body_a->sprite->scale;

        if ((s16)body_a->sprite->scale <= 0xFF)
        {
            body_a->sprite->scale = scale + 0x10;
            if ((s16)body_a->sprite->scale > 0xFF)
            {
                body_a->sprite->scale = 0x100;
                if (HERO_MODE_ACTIVE(body_a->mode))
                {
                    sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
                    ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
                    ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
                }
            }
        }
    }

    // Flag 0x20: B's motion has ended.
    if ((body_b->flags & 0x20) != 0)
    {
        obj_release((struct PoolObj *)body_b->child);
        set_slot_value(0x55, -1);
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x0483818D);
        body_b->count = body_b->count + 1;
        if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
        {
            s32 effectX = partner->targetX / 0x100 + partner->ofsX;
            s32 effectY = partner->targetY / 0x100 + partner->ofsY;

            effect_spawn_at(0x6C4, effectX, effectY, 0, (struct ActorObj *)partner);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2066, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (body_b->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 5, 0x2095, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
        }
        owner->state = hero_b_place_at_target_h;
    }
}

/* Once hero B's animation has finished: plays sound 0x2B, gives hero B action 6 and its child
   action 6, sends B to 24 px left of its target, 12 px up, sets a ~22-frame progress rate and
   moves on to hero_pair_place_both_finish_step. */
void hero_b_place_at_target_h(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 6, 0x2066, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (body_b->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 6, 0x2095, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* 24.8 fixed point to whole units */
            s32 x = body_b->targetX / 0x100 + body_b->ofsX - 0x18;
            s32 y = body_b->targetY / 0x100 + body_b->ofsY;

            place_targets((struct Actor *)body_b, x, y, 0, -1);
            body_b->height = body_b->targetZ / 0x100 + 0xC;
            set_motion_offsets((struct Actor *)body_b, 0x400);
        }
        body_b->handle = 0x2E8; /* 0x4000 / 22 */
        body->state = hero_pair_place_both_finish_step;
    }
}

/* Steps hero B's motion. When it ends: plays sound slot 0x53, and each hero in turn (A, then B)
   walks back to its home spot (its data's target, in 1/256 pixels), takes its idle action facing
   along its span, and clears its state to enter the finish rebuild. */
void hero_pair_place_both_finish_step(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    step_motion((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            place_targets((struct Actor *)body_a, body_a->data->targetX / 0x100, body_a->data->targetY / 0x100,
                body_a->data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite = body_a->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_a->span;

                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = NULL;
            enter_finish_rebuild((struct Actor *)body_a);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, body_b->data->targetX / 0x100, body_b->data->targetY / 0x100,
                body_b->data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite = body_b->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_b->span;

                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = NULL;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20
extern const u8 gRoom149Layer1[];



/*
 * Spawns effect 0x2F7D at the owner, puts hero B (if active) and its child into action 4, sends
 * an active hero B to (0xA0, 0x73, 0x55) from the object the camera follows (gWorld->trackedObj)
 * with height 0x5C and motion offsets 0x433, and goes on to hero_pair_b_window_5f5c.
 */
void hero_b_fx_place_tracked(struct HeroBody *owner)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *bodyB = &heroB->body;
    s32 x;
    s32 y;

    effect_spawn_at(0x2F7D, owner->posX / 0x100, owner->posY / 0x100, owner->posZ / 0x100, (struct ActorObj *)owner);
    if (HERO_MODE_ACTIVE(heroB->body.mode))
    {
        sprite_set_action((struct SpriteObj *)bodyB, 4, 0x2066, 0);
        ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
    }
    if (bodyB->child != 0)
    {
        sprite_set_action((struct SpriteObj *)bodyB->child, 4, 0x2095, 0);
        ((struct HeroSpriteBits *)&bodyB->child->sprite->flags)->mode = 0;
    }
    ((struct HeroSpriteBits *)&bodyB->child->sprite->flags)->mode = 1;
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        x = (s16)obj_last_x(tracked_obj()) + 0xA0;
        y = (s16)obj_last_y(tracked_obj()) + 0x73;
        place_targets((struct Actor *)bodyB, x, y, 0x55, -1);
        {
            u16 height = 0x5C;
            bodyB->height = height;
        }
        set_motion_offsets((struct Actor *)bodyB, 0x433);
    }
    bodyB->unkAE &= 0xFFF;
    owner->state = hero_pair_b_window_5f5c;
}

/*
 * Hero B's pair window: each frame it steps hero B and its child, grows hero A's sprite
 * to full scale, and while the window is open (progress between lead6 and end) waits for
 * the A/B keys (gSys.keys bits 1-2). A key press plays the pair frames and sets the
 * timer's high nibble; once the window passes it moves to hero_b_remove_child_fx or to
 * hero_b_link_ready_objs (when progress is done).
 */
void hero_pair_b_window_5f5c(struct HeroBody *owner)
{
    struct Hero *hero_a;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 rate;
    s32 lead_far;
    s32 near_edge;
    s32 lead_near;
    s32 end;
    u16 scale;

    hero_a = gWorld->slots[HERO_SLOT_A];
    a_body = &hero_a->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = owner->partner;
    step_motion((struct Actor *)b_body);
    b_body->child->posX = b_body->posX;
    b_body->child->posY = b_body->posY;
    b_body->child->posZ = b_body->posZ;

    scale = a_body->sprite->scale;
    if ((s16)a_body->sprite->scale <= 0xFF)
    {
        a_body->sprite->scale = scale + 0x10;
        if ((s16)a_body->sprite->scale > 0xFF)
        {
            a_body->sprite->scale = 0x100;
            if (HERO_MODE_ACTIVE(hero_a->body.mode))
            {
                sprite_set_action((struct SpriteObj *)a_body, 0, -1, 0);
                ((struct HeroMirrorBits *)&a_body->sprite->mirror)->flip = 0;
                ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
            }
        }
    }

    rate = (s16)b_body->handle;
    lead_far = -((rate << 3) + rate) + 0x4000;
    lead_near = 0x4000 - rate * 6;
    near_edge = lead_near;
    end = rate * 10 + 0x4000;
    if (b_body->progress < end)
        ((struct HeroFlagBits *)&b_body->flags)->active = 0;

    if ((b_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, lead_far))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_50(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, near_edge, end))
    {
        set_body_part((struct SpriteObj *)b_body, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, b_body, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)b_body);
            world_mode_set_bit5();
            if (!world_mode_other_keys(2))
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(a_body, b_body, partner);
                else
                    body_speed_100(a_body, b_body, partner);
                display_flush();
            }
            b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((b_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, end))
    {
        world_mode_set_bit5();
        b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)b_body);
        goto after_zero;
    }

    if (b_body->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_other_keys(2))
        goto after_zero;

    b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b_body);
    body_set_pose(6, b_body, 0x2E, 0);

after_zero:
    {
        s32 tmode = b_body->unkAE >> 12;
        if (tmode != 0 && step_in_window(b_body, lead_near, end) && tmode > 1)
        {
            void (*fn)(struct HeroBody *);

            b_body->unkAE &= 0xFFF;
            fn = hero_b_remove_child_fx;
            owner->state = fn;
            fn(owner);
            return;
        }
    }

    if (step_reached(b_body, near_edge))
    {
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action((struct SpriteObj *)b_body, 7, 0x2066, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 0;
        }
        if (b_body->child != 0)
        {
            sprite_set_action((struct SpriteObj *)b_body->child, 7, 0x2095, 0);
            ((struct HeroSpriteBits *)&b_body->child->sprite->flags)->mode = 0;
        }
    }

    if ((b_body->flags & 0x20) != 0)
    {
        set_slot_value(0x11F, -1);
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action((struct SpriteObj *)b_body, 10, 0x2066, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 1;
        }
        if (b_body->child != 0)
        {
            sprite_set_action((struct SpriteObj *)b_body->child, 10, 0x2095, 0);
            ((struct HeroSpriteBits *)&b_body->child->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            place_targets((struct Actor *)b_body, b_body->targetX / 0x100 + b_body->ofsX, b_body->targetY / 0x100 + b_body->ofsY, 0, -1);
            set_motion_speed_aux((struct Actor *)b_body, 0, 0x100);
        }
        owner->state = hero_b_link_ready_objs;
    }
}

/*
 * State: hero B moves and carries its child object along. When the move is done the child is
 * released, both take pose 0xB, every active target in the object list that isn't excluded
 * (flags110 bit 5) is hit (with effect 0x6D4 where it shows one), and B starts a 32-step motion
 * for hero_pair_place_both_finish_adv_alt.
 */
void hero_b_link_ready_objs(struct HeroBody *owner)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *bodyB = &heroB->body;
    s32 i;

    step_motion_scaled((struct Actor *)bodyB);
    bodyB->child->posX = bodyB->posX;
    bodyB->child->posY = bodyB->posY;
    bodyB->child->posZ = bodyB->posZ;
    if ((bodyB->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x9B, -1);
        obj_release((struct PoolObj *)bodyB->child);
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            sprite_set_action((struct SpriteObj *)bodyB, 0xB, 0x2066, 0);
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (bodyB->child != 0)
        {
            sprite_set_action((struct SpriteObj *)bodyB->child, 0xB, 0x2095, 0);
            ((struct HeroSpriteBits *)&bodyB->child->sprite->flags)->mode = 0;
        }
        for (i = 0; i < 6; i++)
        {
            struct Hero *target = gWorld->slots[i];
            struct HeroBody *targetBody = &target->body;

            if ((targetBody->mode & 6) == 4)
            {
                if ((targetBody->data->flags110 & 0x20) == 0)
                {
                    ((struct HeroCcBits *)&bodyB->cc)->low = 0x1E;
                    bodyB->scale = 0xCC;
                    resolve_contact_action((struct PartnerObj *)bodyB, (struct PartnerObj *)targetBody, 0, 0, (s32)(gRoom149Layer1 + 0x20D));
                    bodyB->count = bodyB->count + 1;
                    if (targetBody->data->unkF6 > 0 || (targetBody->data->flags111 & 2) != 0)
                    {
                        s32 fxX = targetBody->targetX / 0x100 + targetBody->ofsX;
                        s32 fxY = targetBody->targetY / 0x100 + targetBody->ofsY;

                        effect_spawn_at(0x6D4, fxX, fxY, 0, (struct ActorObj *)targetBody);
                    }
                }
            }
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            /* progress runs to 0x4000 in 0x20 steps */
            bodyB->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x20);
            bodyB->progress = 0;
            /* clears HERO_FLAG_PROGRESS_DONE */
            ((struct HeroFlagBits *)&bodyB->flags)->active = 0;
        }
        owner->state = hero_pair_place_both_finish_adv_alt;
    }
}

/* Advances hero B's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void hero_pair_place_both_finish_adv_alt(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            place_targets((struct Actor *)body_a, body_a->data->targetX / 0x100, body_a->data->targetY / 0x100,
                body_a->data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite = body_a->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_a->span;

                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = NULL;
            enter_finish_rebuild((struct Actor *)body_a);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, body_b->data->targetX / 0x100, body_b->data->targetY / 0x100,
                body_b->data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite = body_b->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_b->span;

                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = NULL;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}


/* Plays sound 0x15E, starts action 8 on hero B (0x2066) and on its child (0x2095), releases the
 * child and spawns effect 0x69F at hero B's position, then waits in hero_b_start_step_14th. */
void hero_b_remove_child_fx(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    set_slot_value(0x15E, -1); /* plays sound 0x15E */
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 8, 0x2066, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (body_b->child != 0)
    {
        sprite_set_action((struct SpriteObj *)body_b->child, 8, 0x2095, 0);
        ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
    }
    obj_release((struct PoolObj *)body_b->child);
    effect_spawn_at(0x69F, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, (struct ActorObj *)body_b);
    body->state = hero_b_start_step_14th;
}

/* Once the hero B sprite's flag is set, and the hero's mode is 2 or 4, starts a step of 1/14th
   (rate 0x4000 / 14) with progress reset, then moves on to hero_b_link_list_objs. */
void hero_b_start_step_14th(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];

    if ((hero_b->body.sprite->flags & 8) != 0)
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            hero_b->body.handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xE);
            hero_b->body.progress = 0;
            ((struct HeroFlagBits *)&hero_b->body.flags)->active = 0;
        }
        body->state = hero_b_link_list_objs;
    }
}

// Hero B's hit: once its motion has finished (flags bit 5), every list entry in mode 4
// that isn't shielded (data->flags110 bit 5) takes the contact action, counted in hero B's
// count, with a popup (effect 0) where the target shows one. Then hero B and its child
// play action 9 and hero B starts a 32-step motion before hero_b_active_anim_place.
void hero_b_link_list_objs(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *target;
    s32 i;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((body_b->flags & 0x20) != 0)
    {
        for (i = 0; i < 6; i++)
        {
            target = &gWorld->slots[i]->body;
            if ((target->mode & 6) == 4)
            {
                if ((target->data->flags110 & 0x20) == 0)
                {
                    ((struct HeroCcBits *)&body_b->cc)->low = 0x55;
                    body_b->scale = 0xC0;
                    resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)target, 0, 0, (s32)(gRoom149Layer1 + 0x30D));
                    body_b->count++;
                    if (target->data->unkF6 > 0 || (target->data->flags111 & 2) != 0)
                        effect_spawn_at(0, target->targetX / 0x100 + target->ofsX,
                                        target->targetY / 0x100 + target->ofsY, 0, (struct ActorObj *)target);
                }
            }
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 9, 0x2066, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (body_b->child != 0)
        {
            sprite_set_action((struct SpriteObj *)body_b->child, 9, 0x2095, 0);
            ((struct HeroSpriteBits *)&body_b->child->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_b_active_anim_place;
    }
}

/* Pair-move state: advances hero B's motion. When it ends (flag 0x20) and B is on the field, B takes
   action 5 (art 0x2000, or 0x204D with a pose) and moves 0x28 pixels left of its own target spot,
   2 units above its target height, at speed 0x600; then hero_pair_active_place_both takes over. */
void hero_b_active_anim_place(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            place_targets((struct Actor *)body_b, body_b->targetX / 0x100 + body_b->ofsX - 0x28,
                          body_b->targetY / 0x100 + body_b->ofsY, 0, -1);
            body_b->height = body_b->targetZ / 0x100 + 2;
            set_motion_offsets((struct Actor *)body_b, 0x600);
        }
        body->state = hero_pair_active_place_both;
    }
}

// Steps hero B's motion; once it has arrived, puts both heroes back on their home
// positions in their idle pose (facing by their span) and lets each finish its turn.
void hero_pair_active_place_both(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *data;

    step_motion((struct Actor *)body_b);
    /* flags bit 5: the motion has finished */
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        set_slot_value(0x53, -1);

        /* Hero A: back home, idle pose, done. */
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            data = body_a->data;
            place_targets((struct Actor *)body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_a->sprite;
                mirror = 0;
                span = &body_a->span.a;
                if (!(span[0] < span[1]))
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }

        /* Hero B: the same. */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            data = body_b->data;
            place_targets((struct Actor *)body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            {
                struct HeroSprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_b->sprite;
                mirror = 0;
                span = &body_b->span.a;
                if (!(span[0] < span[1]))
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}
