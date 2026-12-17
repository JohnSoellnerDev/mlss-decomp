/* Pair scan of the d-pad targets, the pair's height and follow steps, and the pair pose start. */

#include "global.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/hero_sprite.h"
#include "struct/sys.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"
#include "struct/hero_data_flag_bits.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_scan.h"
#include "system/agb_main.h"
#include "structs.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "hero/pair_child.h"
#include "hero/hero_inline.h"

/* HeroBody.mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

extern struct World *gWorld;

/* Once hero A has no state function (idle), gives an active hero B rate 0x400 and clears its
   active flag, then sends this body on to hero_pair_b_active_slot_anim_next. */
void hero_b_step_rate_16_when_a_idle(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    u32 a_state = (u32)hero_a->body.state;

    if (a_state == 0)
    {
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            hero_b->body.handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            hero_b->body.progress = a_state;
            ((struct HeroFlagBits *)&hero_b->body.flags)->active = 0;
        }
        body->state = hero_pair_b_active_slot_anim_next;
    }
}

/*
 * State: moves hero B along his step; once it ends (flags bit 5) plays sound 0xAF, an active B
 * plays action 1 (0x2063) and an active A goes back to action 0 of his current set, unflipped.
 * The state goes on to hero_b_visible_set_rate_20.
 */
void hero_pair_b_active_slot_anim_next(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0xAF, -1); /* plays sound 0xAF */
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 1, 0x2063, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_b_visible_set_rate_20;
    }
}

/*
 * State: waits for hero B's pose to finish (sprite flag 8), then plays sound 0x88 and, in body
 * modes 2 and 4, gives B action 0xA (0x2063) and restarts its move to its targets so that it
 * takes 20 frames (rate 0x4000 / 20). B's timer is kept to 12 bits and the state goes on to
 * hero_b_step_c94a0.
 */
void hero_b_visible_set_rate_20(struct HeroBody *body)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *bodyB = &heroB->body;

    if ((bodyB->sprite->flags & 8) != 0)
    {
        set_slot_value(0x88, -1); /* plays sound 0x88 */
                  if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            sprite_set_action((struct SpriteObj *)bodyB, 0xA, 0x2063, 0);
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
                  if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            bodyB->progress = 0;
            ((struct HeroFlagBits *)&bodyB->flags)->active = 0;
        }
        bodyB->unkAE = bodyB->unkAE & 0xFFF;
        body->state = hero_b_step_c94a0;
    }
}

extern struct Sys gSys;


/* Hero B steps: frame and layer values when the step starts, a body part and pose on the B key
   inside the window, the reached step or the A/B keys end it; then the rate for the next state. */
void hero_b_step_c94a0(struct HeroBody *body)
{
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_start;
    u32 mode_bits;
    void (*fn)(struct HeroBody *);

    a_body = &gWorld->slots[HERO_SLOT_A]->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    step_end = 0x4000;
    step_start = 0;
    state_stack_advance_progress((struct Actor *)b_body);

    if (b_body->progress < step_end)
    {
        ((struct HeroActiveBits *)&b_body->flags)->active = 0;
    }

    if ((b_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, step_start))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_40(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, step_start, step_end))
    {
        set_body_part((struct SpriteObj *)b_body, 2, 0, 0x14, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(3, b_body, 0, -0x28);
            obj_free_parts((struct SpriteObj *)b_body);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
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

    if (step_reached(b_body, step_end))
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

    if (b_body->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b_body);
    body_set_pose(6, b_body, 0, -0x28);

after_zero:
    {
        /* a timer mode above 1 inside the window starts the step-2 animation */
        s32 timer_mode = b_body->unkAE >> 12;
        if (timer_mode != 0 && step_in_window(b_body, step_start, step_end) && timer_mode > 1)
        {
            b_body->unkAE &= 0xFFF;
            fn = hero_b_anim_start_step2;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((b_body->flags & 0x20) == 0)
        return;

    mode_bits = b_body->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        sprite_set_action((struct SpriteObj *)b_body, 6, 0x2063, 0);
        ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 1;
    }
    mode_bits = b_body->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        b_body->handle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 7);
        b_body->progress = 0;
        ((struct HeroActiveBits *)&b_body->flags)->active = 0;
    }
    body->state = hero_b_active_fx_a_anim;
}

/* HeroBody.flags bit 5: the current motion or progress run has finished. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8



/* Once hero B's progress run ends: plays sound 0x7E, starts hero A's action 9 (0x2034) in play mode 1
 * if A is in play, spawns effect 0 on hero A and moves on to hero_b_sprite_active_start_step. */
void hero_b_active_fx_a_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((body_b->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x7E, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 9, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
        body->state = hero_b_sprite_active_start_step;
    }
}

/* Once hero B's animation finishes: plays sound 0xAF, starts B's action 7 (0x2063) and a 35-frame
 * progress run (rate 0x4000 / 35), then moves on to hero_a_active_place_partner_fx. */
void hero_b_sprite_active_start_step(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 7, 0x2063, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 35);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_a_active_place_partner_fx;
    }
}

/* Once hero B's progress run ends: plays sound 0x7E with an effect on hero A, sends A to 10 px left
 * of its partner's target at speed 0x400 in action 0xA (0x2034), then moves on to
 * hero_b_step_link_partner_fx. */
void hero_a_active_place_partner_fx(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((body_b->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x7E, -1);
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            place_targets((struct Actor *)body_a, partner->targetX / 0x100 + partner->ofsX - 0xA,
                          partner->targetY / 0x100 + partner->ofsY, partner->targetZ / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xA, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_b_step_link_partner_fx;
    }
}

/* Despite the name, moves hero A (sent off by hero_a_active_place_partner_fx) towards its partner.
 * Once the motion is done: plays sound 0x63, resets A's scale, resolves A's contact with the
 * partner and counts it, puts effect 0 on the partner if its data has unkF6 > 0 or flags111 bit 1,
 * plays A's action 0xB (0x2034) and moves on to hero_a_sprite_active_target_or_next. */
void hero_b_step_link_partner_fx(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->partner;

    step_motion((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x040300AB);
        body_a->count = body_a->count + 1;
        if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
        {
            /* partner's spot, 24.8 fixed point to whole units */
            effect_spawn_at(0, partner->targetX / 0x100 + partner->ofsX,
                            partner->targetY / 0x100 + partner->ofsY, 0, (struct ActorObj *)partner);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xB, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_sprite_active_target_or_next;
    }
}

/* Waits for hero A's animation to end. If A stands at ground level (targetZ 0), A's own state
 * becomes hero_pair_finish_place_both; otherwise A hops back down to 0x3A px left of its target
 * (arc height targetZ + 8) and this state moves on to hero_a_step_range_pose_fx. */
void hero_a_sprite_active_target_or_next(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (body_a->targetZ == 0)
        {
            if (HERO_MODE_ACTIVE(body_a->mode))
            {
                body_a->state = hero_pair_finish_place_both;
            }
        }
        else
        {
            if (HERO_MODE_ACTIVE(body_a->mode))
            {
                /* 24.8 fixed point to whole units */
                place_targets((struct Actor *)body_a, body_a->targetX / 0x100 + body_a->ofsX - 0x3A,
                              body_a->targetY / 0x100 + body_a->ofsY, 0, -1);
                body_a->height = body_a->targetZ / 0x100 + 8;
                set_motion_offsets((struct Actor *)body_a, 0x500);
            }
            body_a->unkAE = body_a->unkAE & 0xFFF;
            body->state = hero_a_step_range_pose_fx;
        }
    }
}



/* State step for hero A: moves along its motion. Once the progress passes the turn point
   motionY / motionX (0x4000 = whole step) it switches to action 6, and when the motion ends
   (flags bit 5) it clears slot 0x2E, switches to action 8, spawns effect 0x33 at its position
   and the next state is hero_pair_pose_a_anim. */
void hero_a_step_range_pose_fx(struct HeroBody *body)
{
    struct Hero *heroA;
    struct HeroBody *bodyA;
    s32 reached;
    register s32 turnPoint asm("r2");
    s32 progress;
    s32 motionX;
    s32 motionY;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    step_motion((struct Actor *)bodyA);
    motionX = heroA->body.arcSpeed;
    motionY = heroA->body.unk98;
    turnPoint = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(motionY << 14, motionX);
    if (heroA->body.step <= turnPoint)
    {
        progress = heroA->body.progress;
        reached = 1;
        if (progress >= turnPoint)
            goto done;
    }
    reached = 0;
done:
    if (reached)
    {
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 6, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
        }
    }
    if (bodyA->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)bodyA, 8, 0x2000, 0);
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0x33, bodyA->posX / 0x100, bodyA->posY / 0x100, bodyA->posZ / 0x100, (struct ActorObj *)bodyA);
        body->state = hero_pair_pose_a_anim;
    }
}

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

/* HeroBody.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)



/* Waits for hero A's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_finish_place_both(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if ((body_a->sprite->flags & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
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
        if (HERO_MODE_ACTIVE(body_a->mode))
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
    }
}

/* Pair-move state: hero B, if on the field, takes action 2 (animation 0x2063, played once) and
   starts a 2-frame progress timer; hero_b_active_fx_a_step_rate waits for it to run out. */
void hero_b_anim_start_step2(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2063, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->handle = HERO_RATE_FRAMES(2);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = hero_b_active_fx_a_step_rate;
}

/* Waits for hero B's progress timer; once it has run out, spawns effect 0x2FE6 at hero A, sets
   slot 0x7C, starts a 24-frame progress timer on hero A and goes on with
   hero_a_active_place_b_anim_fx. */
void hero_b_active_fx_a_step_rate(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((body_b->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        effect_spawn_at(0x2FE6, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
        set_slot_value(0x7C, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = HERO_RATE_FRAMES(24);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_place_b_anim_fx;
    }
}

/* Grows hero A's sprite back to normal size while its progress runs; when it's
   done, hero B jumps onto hero A's target, both heroes take their next pose, an
   effect is spawned at hero A and hero B's state moves on to its step window. */
void hero_a_active_place_b_anim_fx(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress((struct Actor *)body_a);
    /* 0x100 is normal size */
    body_a->sprite->scale = 0x110 - body_a->progress / 0x40;
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, body_a->targetX / 0x100 + body_a->ofsX, body_a->targetY / 0x100 + body_a->ofsY, 6, -1);
            {
                u16 height = 0x3C;
                body_b->height = height;
            }
            set_motion_offsets((struct Actor *)body_b, 0x399);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 6, 0x2053, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        body_a->sprite->scale = 0x100;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        effect_spawn_at(0x2FF9, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
        body_a->place = 0;
        body_a->unkA4 = 1;
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_b_step_window_a568;
    }
}

/* Hero B steps toward hero A: its progress advances and its scale follows its height. Inside the step
   window the A key sets the top nibble of its timer (a pending command, low 12 bits kept). A pending
   command of 2 counts a hit on hero A (unk9C) and sets hero A's pose and effects at two marks of that
   count; at the end of the step hero B takes hero A's height and passes to hero_pair_z_step_place_partner. */
void hero_b_step_window_a568(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 stepStart;
    s32 stepEnd;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    stepStart = 0;
    stepEnd = 0x4000;
    step_motion((struct Actor *)body_b);

    if (body_b->posZ < body_b->targetZ && body_b->posZ / 0x100 < 0x10)
        body_a->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body_b->posZ, 0x10);

    if (body_b->progress < stepEnd)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((body_b->unkAE >> 12) != 0)
        goto judged;

    if (step_reached(body_b, 0))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_40(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, stepStart, stepEnd))
    {
        set_body_part((struct SpriteObj *)body_a, 1, 0x16, 0, 1);
        if ((gSys.keys[1].pressed & 1) != 0)
            body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x2000;
    }

    if ((body_b->unkAE >> 12) != 0)
        goto judged;

    if (step_reached(body_b, stepEnd))
    {
        world_mode_set_bit4();
        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        goto judged;
    }

    if (body_b->progress > stepEnd)
        goto judged;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto judged;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto judged;

    body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);

judged:
    {
        s32 timerMode = body_b->unkAE >> 12;
        s32 limit;
        s32 firstMark;
        s32 secondMark;

        if (timerMode != 0 && step_in_window(body_b, stepStart, stepEnd) && timerMode == 2)
        {
            body_a->place++;
            body_b->unkAE &= 0xFFF;
            if ((gWorld->flags2BF.byte & 0xC0) == 0)
            {
                limit = 3 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x3C, body_a->place + 0x14);
                if (limit > 3)
                    limit = 3;
                firstMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(3, 3);
                secondMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(8, 3);
            }
            else if ((gWorld->flags2BF.byte & 0xC0) == 0x40)
            {
                limit = 10 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(200, body_a->place + 0x14);
                if (limit > 6)
                    limit = 6;
                firstMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(6, 3);
                secondMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xE, 3);
            }
            else
            {
                limit = 13 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x104, body_a->place + 0x14);
                if (limit > 9)
                    limit = 9;
                firstMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(9, 3);
                secondMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x14, 3);
            }
            if (body_a->unkA4 < limit + 1)
            {
                body_a->unkA4++;
                body_set_pose(1, body_a, 0x16, -0x18);
                if (body_a->unkA4 == firstMark + 1)
                {
                    effect_spawn_at(0x2FF9, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
                    if (HERO_MODE_ACTIVE(body_a->mode))
                    {
                        sprite_set_action((struct SpriteObj *)body_a, 1, 0x2035, 0);
                        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
                    }
                }
                if (body_a->unkA4 == secondMark + 1)
                {
                    effect_spawn_at(0x2FF9, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
                    if (HERO_MODE_ACTIVE(body_a->mode))
                    {
                        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2035, 0);
                        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
                    }
                }
            }
        }
    }

    if ((body_b->flags & 0x20) != 0)
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        body_b->posZ = body_a->posZ - ((0x100 - (s16)body_a->sprite->scale) << 4);
        sprite_set_action((struct SpriteObj *)body_b, body_a->sprite->unk21, 0x2064, body_a->sprite->unk23);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        body->state = hero_pair_z_step_place_partner;
    }
}

/*
 * State: hero A's sprite grows back to full size (scale 0x100) by 0x10 a frame while hero B rises
 * a pixel a frame; once A is full size, B is back at Z 0. Then, in body modes 2 and 4, A starts
 * moving (from rest, accelerating by 0x33) to the partner's target plus its offsets, sound 0x8C
 * plays (sound_play: set_slot_value queues the song) and the state goes on to hero_pair_follow_ae14.
 */
void hero_pair_z_step_place_partner(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *heroA = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *heroB = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;
    u16 scale = heroA->sprite->scale;

    if ((s16)heroA->sprite->scale <= 0xFF)
    {
        heroA->sprite->scale = scale + 0x10;
        heroB->posZ += 0x100; /* 1 pixel */
        if ((s16)heroA->sprite->scale > 0x100)
        {
            heroA->sprite->scale = 0x100;
            heroB->posZ = 0;
        }
    }
    else
    {
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            s32 destX = partner->targetX / 0x100 + partner->ofsX;
            s32 destY = partner->targetY / 0x100 + partner->ofsY;
            place_targets((struct Actor *)heroA, destX, destY, 0, -1);
            set_motion_speed_aux((struct Actor *)heroA, 0, 0x33);
        }
        set_slot_value(0x8C, -1); /* play sound 0x8C at the current volume */
        body->state = hero_pair_follow_ae14;
    }
}

/* Hero B follows hero A's position while the pair is linked. Each frame A counts down its press
   counter, playing the effects and poses at the first and last counts. When the counter runs out
   A settles and the pair's state moves on; otherwise the link is kept and the state moves to
   the apply step. */
void hero_pair_follow_ae14(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;
    struct HeroBody *other;
    s32 first;
    s32 last;
    s32 mode;
    s32 i;

    step_motion_scaled((struct Actor *)body_a);
    body_b->posX = body_a->posX;
    body_b->posY = body_a->posY;
    body_b->posZ = body_a->posZ;
    if ((hero->body.flags & 0x20) == 0)
    {
        hero->body.unkAE = body_a->targetX - body_a->posX;
        hero->body.jitterX = body_a->targetY - body_a->posY;
    }
    if ((hero->body.flags & 0x20) == 0)
        return;

    effect_spawn_at(0x2FF9, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
    hero->body.unkA4--;
    mode = gWorld->flags2BF.byte & 0xC0;
    if (mode == 0)
    {
        first = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(3, 3);
        last = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(8, 3);
    }
    else if (mode == 0x40)
    {
        first = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(10, 3);
        last = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x16, 3);
    }
    else
    {
        first = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(13, 3);
        last = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x1C, 3);
    }
    if (body_a->unkA4 == last)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 1, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        sprite_set_action((struct SpriteObj *)body_b, body_a->sprite->unk21, 0, 0);
    }
    if (body_a->unkA4 == first)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        sprite_set_action((struct SpriteObj *)body_b, body_a->sprite->unk21, 0, 0);
    }
    set_slot_value(0x55, -1);
    i = 0;
    while (1)
    {
        other = &gWorld->slots[i]->body;
        if (other != partner && (other->mode & 6) == 4 && (other->data->flags110 & 0x20) == 0)
            break;
        if (++i >= 6)
        {
            ((struct HeroFlag111Bits *)&partner->data->flags111)->bit1 = 1;
            break;
        }
    }
    if (body_a->unkA4 <= 0)
        ((struct HeroFlag111Bits *)&partner->data->flags111)->bit1 = 1;
    body_set_pose(2, body_b, 0, -0x30);
    ((struct HeroCcBits *)&body_a->cc)->low = 0;
    body_a->scale = 0x100;
    resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x040301AB);
    body_a->count++;
    if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2))
    {
        switch (body->sprite->unk21)
        {
        case 0:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x2E65, x, y, 0, (struct ActorObj *)partner);
            break;
        }
        case 1:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x2E7A, x, y, 0, (struct ActorObj *)partner);
            break;
        }
        case 2:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x2E93, x, y, 0, (struct ActorObj *)partner);
            break;
        }
        default:
        {
            s32 x = partner->targetX / 0x100 + partner->ofsX;
            s32 y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0, x, y, 0, (struct ActorObj *)partner);
            break;
        }
        }
        if ((partner->data->flags111 & 2) && partner->data->unkF6 <= 0)
            body_a->unkA4 = 0;
    }
    if (body_a->unkA4 <= 0)
    {
        body_a->unkA4 = 0;
        body_a->unkAE = -MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(((s16)body_a->unkAE / 64) * (s16)body_a->unkAE + body_a->jitterX * (body_a->jitterX / 64)) * 8;
        body_a->jitterX = 0;
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 9, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 9, 0x2064, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            body->state = hero_a_jitter_dx_step_anim;
    }
    else
    {
        body_a->place = 40;
        body_a->unkA0 = partner_scan_flags(body_b);
        if ((u32)body_a->unkA0 != 0)
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        body->state = hero_a_jitter_apply_partner;
    }
}

/*
 * State: hero A slides with hero B on top of it, its velocity decaying to 90% a frame. While a
 * cursor is shown over B, B aims (hero_pair_find_partner); a press of A, B or the D-pad hides the
 * cursor and makes B's target A's. When the slide's frames run out the cursor goes and, in body
 * modes 2 and 4, the state goes on to hero_pair_z_step_place_partner.
 */
void hero_a_jitter_apply_partner(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((u32)body_a->unkA0 != 0)
    {
        set_body_part((struct SpriteObj *)body_b, body_a->unkA0, 0, -0x30, 0);
    }
    /* timer and jitterY are the slide's X and Y velocity */
    body_a->unkAE = (s16)body_a->unkAE * 0xE6 / 0x100;
    body_a->jitterX = body_a->jitterX * 0xE6 / 0x100;
    body_a->posX += (s16)body_a->unkAE;
    body_b->posX = body_a->posX;
    body_a->posY += body_a->jitterX;
    body_b->posY = body_a->posY;
    if ((u32)body_a->unkA0 != 0)
    {
        hero_pair_find_partner(body_b);
        if ((gSys.keys[1].held & 0xF3) != 0) /* A, B or the D-pad */
        {
            body_a->unkA0 = 0;
            if (body_a->partner != body_b->partner)
            {
                body_a->partner = body_b->partner;
            }
            obj_free_parts((struct SpriteObj *)body_b);
            display_flush();
        }
    }
    if ((s32)body_a->place > 0)
    {
        body_a->place--;
    }
    else
    {
        obj_free_parts((struct SpriteObj *)body_b);
        display_flush();
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
        {
            body->state = hero_pair_z_step_place_partner;
        }
    }
}

/*
 * Slides hero A, with hero B on top of it, along X: the velocity decays to 90% a frame, but
 * while 10% of the distance from A's target + 0x3C pixels to the partner's target is further
 * left, it moves half way there. Once A is down to under a pixel a frame it plays action 4
 * (0x2035) on A and action 8 (0x2053) on B, restarts B's motion (rate 0x4000 / 14), keeps B's
 * timer to 12 bits and goes on to hero_b_step_window_cb508. Actions only play in body modes 2
 * and 4.
 */
void hero_a_jitter_dx_step_anim(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;
    s32 stopX = body_a->targetX + 0x3C00;
    s32 pull = (partner->targetX - stopX) * 25 / 0x100;

    body_a->unkAE = (s16)body_a->unkAE * 0xE6 / 0x100;
    if (pull < (s16)body_a->unkAE)
    {
        body_a->unkAE = ((s16)body_a->unkAE + pull) / 2;
    }
    body_a->posX += (s16)body_a->unkAE;
    body_b->posX = body_a->posX;
    if ((s16)body_a->unkAE >= -256)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 4, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 8, 0x2053, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(0x4000, 14);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_b_step_window_cb508;
    }
}

/*
 * Hero B's step window: while B's progress sits inside the window (0 to 0x4000 of its step) it
 * frames the pair, shows the cursor tiles, and reads the pad. Pressing A or B ends the pose
 * (action 7 or 6), frees its parts and sets the timer to 0x1000 or 0x2000. When the window
 * ends or the pair finishes, hero A's slide is cancelled and B moves on to the place-target
 * and pose states (hero_b_step_in_range_pose_fx when done). A timer above 1 hands off to
 * hero_pair_prepare_anim.
 */
void hero_b_step_window_cb508(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct Hero *heroB;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 windowStart;
    s32 windowEnd;
    void (*nextState)(struct HeroBody *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    body_b = &heroB->body;
    partner = body->partner;
    windowStart = 0;
    windowEnd = 0x4000;
    state_stack_advance_progress((struct Actor *)body_b);

    if ((gWorld->mode.byte & 0xC0) != 0)
    {
        if (body_b->progress < windowEnd)
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;

        if ((body_b->unkAE >> 12) != 0)
            goto after_zero;

        if (step_reached(body_b, windowStart))
        {
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_20(body_a, body_b, partner);
            else
                body_speed_100(body_a, body_b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(body_b, windowStart, windowEnd))
        {
            set_body_part((struct SpriteObj *)body_b, 0xFF000002, -0x18, -0x30, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                body_set_pose(7, body_b, -0x2B, -0x28);
                obj_free_parts((struct SpriteObj *)body_b);
                world_mode_set_bit5();
                if (!world_mode_other_keys(2))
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

        if (step_reached(body_b, windowEnd))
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

        if (body_b->progress > windowEnd)
            goto after_zero;

        if ((gSys.keys[1].pressed & 0xFF000002) == 0)
        {
            if ((gSys.keys[1].pressed & 3) == 0)
                goto after_zero;
        }

        world_mode_set_bit5();
        if (world_mode_other_keys(0xFF000002))
            goto after_zero;

        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        body_set_pose(6, body_b, -0x2B, -0x28);

    after_zero:
        {
            s32 tmode = body_b->unkAE >> 12;
            if (tmode != 0 && step_in_window(body_b, windowStart, windowEnd) && tmode > 1)
            {
                body_b->unkAE &= 0xFFF;
                nextState = hero_pair_prepare_anim;
                body->state = nextState;
                nextState(body);
                return;
            }
        }
    }

    if ((body_b->flags & 0x20) != 0)
    {
        ((struct HeroFlag111Bits *)&partner->data->flags111)->bit1 = 0;
        if (partner->data->unkF6 == 0)
            obj_stop((struct Actor *)partner);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(0x4000, 10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
            body_a->state = hero_a_active_place_target_anim;
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, body_b->targetX / 0x100 + body_b->ofsX - 0x32, body_b->targetY / 0x100 + body_b->ofsY + 0x14, 0, -1);
            {
                u16 height = 0x28;
                body_b->height = height;
            }
            set_motion_offsets((struct Actor *)body_b, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_step_in_range_pose_fx;
    }
}

// Moves hero B on along its motion. Once the motion's progress reaches the point
// (unk98 << 14) / unk94 (with step not past it) it plays action 6; when the motion ends it
// plays sound 0x2E and action 8, spawns effect 0x33 at hero B and goes on to
// hero_b_sprite_active_place_finish. The actions are only played in body modes 2 and 4.
void hero_b_step_in_range_pose_fx(struct HeroBody *body)
{
    struct Hero *heroB;
    struct HeroBody *bodyB;
    s32 reached;
    s32 point;
    s32 progress;
    s32 whole;
    s32 part;

    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    step_motion((struct Actor *)bodyB);
    whole = heroB->body.arcSpeed;
    part = heroB->body.unk98;
    point = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(part << 14, whole);
    if (heroB->body.step <= point)
    {
        register s16 *progressp asm("r0") = &heroB->body.progress;

        progress = *progressp;
        reached = 1;
        if (progress >= point)
            goto reached_done;
    }
    reached = 0;
reached_done:
    if (reached)
    {
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 6, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 6, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
        }
    }
    if (bodyB->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 8, 0x204D, 0);
            }
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0x33, bodyB->posX / 0x100, bodyB->posY / 0x100, bodyB->posZ / 0x100, (struct ActorObj *)bodyB);
        body->state = hero_b_sprite_active_place_finish;
    }
}

/* HeroBody.flags bit set once the body's current motion has finished. */
#define HERO_FLAG_MOTION_DONE 0x20

u32 mt19937_next(void);
u32 rand_below(u32 range, u32 rnd);

/* Once hero B's animation has finished: plays sound 0x53, sends hero B back to its home spot, gives it
   its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_b_sprite_active_place_finish(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* home position, 24.8 fixed point to whole units */
            struct HeroData *data = body_b->data;

            place_targets((struct Actor *)body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            }
            {
                struct HeroSprite *sprite = body_b->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_b->span;

                if (span->a >= span->b)
                {
                    flip = 1;
                }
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

/* State of hero A: advances its body's progress; once done, plays sound 0x2B and, while the body is
 * active, sends it to 30 left and 10 up of where it stands (position 24.8 fixed point plus its
 * ofsX/ofsY), at height 0x24 with motion 0x480, and starts sprite action 0x2035. Then waits in
 * hero_pair_anim_a_wait. */
void hero_a_active_place_target_anim(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x2B, -1); /* plays sound 0x2B */
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            s32 x = body_a->targetX / 0x100 + body_a->ofsX - 30;
            s32 y = body_a->targetY / 0x100 + body_a->ofsY - 10;

            place_targets((struct Actor *)body_a, x, y, 0, -1);
            {
                u16 height = 0x24;

                body_a->height = height;
            }
            set_motion_offsets((struct Actor *)body_a, 0x480);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_pair_anim_a_wait;
    }
}

/* Hero A's counterpart of hero_b_sprite_active_place_finish: once hero A's sprite has finished its
   animation (sprite flag 8), plays sound 0x53 (set_slot_value queues a song, -1 keeps the volume) and,
   while hero A is in mode 2 or 4, sends it back to its data's target point, gives it its standing
   action (0x2002, or 0x204F when it has a pose index) facing by its span, clears its state and
   rebuilds it with enter_finish_rebuild. */
void hero_a_sprite_active_place_finish(void)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;

    if ((body_a->sprite->flags & 8) != 0)
    {
        set_slot_value(0x53, -1);
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            struct HeroData *data = body_a->data;

            place_targets((struct Actor *)body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            }
            {
                struct HeroSprite *sprite = body_a->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &body_a->span;

                if (span->a >= span->b)
                {
                    flip = 1;
                }
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }
    }
}

/*
 * Chooses the target the Bros aim at (body->partner) among the 6 slots of gWorld->objList.
 * When there is no target, or it is no longer active (mode & 6 == 4), one of the active,
 * selectable slots is picked at random (each new candidate replaces the pick with chance 1/seen).
 * Otherwise a D-pad press moves the target: of the active slots lying ahead in the pressed
 * direction, the one with the smallest (along^2 + across^2) / along wins, i.e. the nearest one,
 * preferring those straight ahead.
 */
void hero_pair_find_partner(struct HeroBody *body)
{
    struct HeroBody *target = body->partner;
    s32 along;
    s32 across;
    s32 from_x;
    s32 from_y;
    s32 best_score;
    s32 slot;

    if (target == 0 || (target->mode & 6) != 4)
    {
        u32 seen = 0;
        s32 k = 0;

        do
        {
            struct HeroBody *cand = &gWorld->slots[k]->body;

            if ((cand->mode & 6) == 4 && (cand->data->flags110 & 0x20) == 0)
            {
                u32 rnd;

                seen++;
                rnd = mt19937_next();
                if (rand_below(seen, rnd) == 0)
                {
                    body->partner = cand;
                }
            }
            {
                s32 next = k + 1;

                cand = &gWorld->slots[next]->body;
            }
            if ((cand->mode & 6) == 4 && (cand->data->flags110 & 0x20) == 0)
            {
                u32 rnd;

                seen++;
                rnd = mt19937_next();
                if (rand_below(seen, rnd) == 0)
                {
                    body->partner = cand;
                }
            }
            k += 2;
        } while (k <= 5);
    }
    else
    {
        if ((gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) == 0)
        {
            return;
        }
        from_x = target->targetX / 0x100 + target->data->ext->ofsA;
        from_y = target->targetY / 0x100 + target->data->ext->ofsB;
        best_score = 0x7FFFFFFF;
        for (slot = 0; slot <= 5; slot++)
        {
            struct Hero *obj = gWorld->slots[slot];
            s32 dpad = gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN);

            switch (dpad)
            {
                case DPAD_UP:
                    along = from_y - (obj->body.targetY / 0x100 + obj->ext->ofsB);
                    across = (obj->body.targetX / 0x100 + obj->ext->ofsA) - from_x;
                    break;
                case DPAD_DOWN:
                    along = (obj->body.targetY / 0x100 + obj->ext->ofsB) - from_y;
                    across = (obj->body.targetX / 0x100 + obj->ext->ofsA) - from_x;
                    break;
                case DPAD_LEFT:
                    along = from_x - (obj->body.targetX / 0x100 + obj->ext->ofsA);
                    across = (obj->body.targetY / 0x100 + obj->ext->ofsB) - from_y;
                    break;
                case DPAD_RIGHT:
                    along = (obj->body.targetX / 0x100 + obj->ext->ofsA) - from_x;
                    across = (obj->body.targetY / 0x100 + obj->ext->ofsB) - from_y;
                    break;
            }
            if ((obj->flags110 & 0x20) == 0 && (obj->body.mode & 6) == 4)
            {
                s32 score = along * along + across * across;

                if (along > 0)
                {
                    score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, along);
                    if (best_score > score)
                    {
                        best_score = score;
                        body->partner = &obj->body;
                    }
                }
            }
        }
    }
}

/* Which d-pad directions lead from the current target (body->partner) to another one: for
   each direction, the six world objects ahead of it are scored by distance² / distance ahead
   (smaller is better), and the direction's key bit is set when the best one isn't the
   current target. */
u32 partner_scan_flags(struct HeroBody *body)
{
    u32 dirs = 0;
    struct HeroBody *best;
    s32 originX;
    s32 originY;
    s32 bestScore;

    best = body->partner;
    originX = best->targetX / 0x100 + best->data->ext->ofsA;
    originY = best->targetY / 0x100 + best->data->ext->ofsB;

    bestScore = 0x7FFFFFFF;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->slots[i];
            s32 ahead = originY - (cand->body.targetY / 0x100 + cand->ext->ofsB);
            s32 side = (cand->body.targetX / 0x100 + cand->ext->ofsA) - originX;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_UP;
    bestScore = 0x7FFFFFFF;
    best = body->partner;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->slots[i];
            s32 ahead = (cand->body.targetY / 0x100 + cand->ext->ofsB) - originY;
            s32 side = (cand->body.targetX / 0x100 + cand->ext->ofsA) - originX;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_DOWN;
    bestScore = 0x7FFFFFFF;
    best = body->partner;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->slots[i];
            s32 ahead = originX - (cand->body.targetX / 0x100 + cand->ext->ofsA);
            s32 side = (cand->body.targetY / 0x100 + cand->ext->ofsB) - originY;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_LEFT;
    bestScore = 0x7FFFFFFF;
    best = body->partner;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct Hero *cand = gWorld->slots[i];
            s32 ahead = (cand->body.targetX / 0x100 + cand->ext->ofsA) - originX;
            s32 side = (cand->body.targetY / 0x100 + cand->ext->ofsB) - originY;
            s32 score;

            if (cand->flags110 & 0x20)
                continue;
            if ((cand->body.mode & 6) != 4)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != body->partner)
        dirs |= DPAD_RIGHT;

    return dirs;
}

/* Party flag bytes read as bits 0-5 and as bits 2-7 (see code_080D3644 PoseByte47/49) */
struct PartyFlagsLow6
{
    u8 low6 : 6;
    u8 hi2 : 2;
} __attribute__((packed));

struct PartyFlagsHigh6
{
    u32 low2 : 2;
    u32 high6 : 6;
} __attribute__((packed));
extern u8 *gParty;



// Pair move, first step: sets the top two bits of the world's mode byte, puts hero A's byte 0x75
// (the draw depth) 8 below hero B's, and switches both drawn heroes to action 5 (anims 0x2035 for
// A, 0x2064 for B, looping); hero_pair_anim_b_rate10 follows.
void hero_pair_prepare_anim(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    u8 mode;

    mode = gWorld->mode.byte;
    gWorld->mode.byte = mode | 0xC0;
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    body_a->unk75 = body_b->unk75 - 8;
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 5, 0x2035, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 5, 0x2064, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    body->state = hero_pair_anim_b_rate10;
}

// Pair move, second step: once hero B's animation from hero_pair_prepare_anim ends, plays sound
// 0x88, switches both drawn heroes to action 6 (anims 0x2035 for A, 0x2064 for B), starts a
// 10-frame motion for hero B and goes on to hero_pair_b_step_cc7a0.
void hero_pair_anim_b_rate10(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x88, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 6, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 6, 0x2064, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            // Motion over 10 frames: progress runs to 0x4000 in steps of rate.
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 10);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_pair_b_step_cc7a0;
    }
}

/* Hero pair B step: the B hero's window runs from the step start to the full step; the A
   key inside it moves the A hero into its pose and sets the timer, a reached step or a
   key ends it, and a timer mode above 1 hands over to the rate-8 animation. */
void hero_pair_b_step_cc7a0(struct HeroBody *body)
{
    struct HeroBody *a_body;
    struct Hero *hero_b;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_start;
    s32 step_full;
    void (*fn)(struct HeroBody *);

    a_body = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    b_body = &hero_b->body;
    partner = body->partner;
    step_start = 0;
    step_full = 0x4000;
    state_stack_advance_progress((struct Actor *)b_body);

    if (b_body->progress < step_full)
        ((struct HeroFlagBits *)&b_body->flags)->active = 0;

    if ((b_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, step_start))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, step_start, step_full))
    {
        set_body_part((struct SpriteObj *)a_body, 1, -0x1C, -0xC, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, a_body, -0x28, -0x18);
            obj_free_parts((struct SpriteObj *)a_body);
            world_mode_set_bit4();
            if (!world_mode_bit3())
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

    if (step_reached(b_body, step_full))
    {
        world_mode_set_bit4();
        b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (b_body->progress > step_full)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    b_body->unkAE = (b_body->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a_body);
    body_set_pose(6, a_body, -0x28, -0x18);

after_zero:
    {
        /* a timer mode above 1 inside the window starts the rate-8 animation */
        s32 timer_mode = b_body->unkAE >> 12;
        if (timer_mode != 0 && step_in_window(b_body, step_start, step_full) && timer_mode > 1)
        {
            b_body->unkAE &= 0xFFF;
            fn = hero_pair_anim7_b_rate8;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((b_body->flags & 0x20) != 0)
    {
        set_slot_value(0x32, -1);
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action((struct SpriteObj *)a_body, 8, 0x2035, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action((struct SpriteObj *)b_body, 8, 0x2064, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            b_body->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            b_body->progress = 0;
            ((struct HeroFlagBits *)&b_body->flags)->active = 0;
        }
        body->state = hero_pair_link_b_fx_rate20;
    }
}

/* Hero B's hit on its target (body->partner): once B's motion is done, sound 0x63, the target's link
   bit is cleared and attack 0x040322AB applied. A target that survives gets effect 0x71F at height
   0x10. B then takes a 20-frame step and the pair goes on to pair_scan_hero_pair_place_both_finish. */
void hero_pair_link_b_fx_rate20(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->partner;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroDataFlagBits *)&target->data->flags111)->partnerLinked = 0;
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)target, 0, 0, 0x040322AB);
        body_b->count = body_b->count + 1;
        if (target->data->unkF6 > 0 || (target->data->flags111 & 2) != 0)
        {
            s32 x = (target->targetX / 256) + target->ofsX;
            s32 y = (target->targetY / 256) + target->ofsY;
            effect_spawn_at(0x71F, x, y, 0x10, (struct ActorObj *)target);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = pair_scan_hero_pair_place_both_finish;
    }
}

// Advances hero B's motion; once it has finished, puts hero B and then hero A back on
// their home positions in their idle pose (facing by their span) and lets each finish its turn.
void pair_scan_hero_pair_place_both_finish(struct HeroBody *self)
{
    struct HeroBody *bodyA;
    struct Hero *heroB;
    struct HeroBody *bodyB;
    struct HeroData *data;
    s32 t;
    s32 homeX;
    s32 homeY;
    s32 homeH;
    s16 *span;

    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    state_stack_advance_progress((struct Actor *)bodyB);
    /* flags bit 5: the motion has finished */
    if (heroB->body.flags & 0x20)
    {
        set_slot_value(0x53, -1);

        /* Hero B: back home (pixels, rounded towards zero), idle pose, done. */
        if ((heroB->body.mode & 6) == 2 || (heroB->body.mode & 6) == 4)
        {
            data = bodyB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets((struct Actor *)bodyB, homeX, homeY, homeH, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = &bodyB->span.a)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }

        /* Hero A: the same. */
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets((struct Actor *)bodyA, homeX, homeY, homeH, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = &bodyA->span.a)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }
    }
}

// Pair move, wind-up for hero B's strong hit: switches both drawn heroes to action 7 (anims
// 0x2035 for A, 0x2064 for B) in sprite mode 1, starts an 8-frame motion for hero B and goes
// on to hero_pair_link_b_fx_rate20_alt.
void hero_pair_anim7_b_rate8(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if (HERO_MODE_ACTIVE(hero_a->body.mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 7, 0x2035, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 7, 0x2064, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        // Motion over 8 frames: progress runs to 0x4000 in steps of rate.
        body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = hero_pair_link_b_fx_rate20_alt;
}

/* Hero B's strong hit on its target (body->partner): once B's motion is done, sound 0x55, the
   target's link bit is cleared and attack 0x050323AB applied. A target that survives gets effect
   0x2F6F (0x2E93 when its effect descriptor's upper nibble at 0x1C is 0). B then takes a 20-frame
   step and the pair goes on to pair_scan_hero_pair_place_both_finish_alt. */
void hero_pair_link_b_fx_rate20_alt(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->partner;
    u32 effectId;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x55, -1);
        ((struct HeroDataFlagBits *)&target->data->flags111)->partnerLinked = 0;
        ((struct HeroCcBits *)&body_b->cc)->low = 0x50;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)target, 0, 0, 0x050323AB);
        body_b->count = body_b->count + 1;
        if (target->data->unkF6 > 0 || (target->data->flags111 & 2) != 0)
        {
            s32 x = (target->targetX / 256) + target->ofsX;
            s32 y = (target->targetY / 256) + target->ofsY;
            u32 kind = target->data->effect->unk1C >> 4;
            effectId = 0x2F6F;
            if (kind == 0)
            {
                effectId -= 0xDC;
            }
            effect_spawn_at(effectId, x, y, 0, (struct ActorObj *)target);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = pair_scan_hero_pair_place_both_finish_alt;
    }
}

/*
 * Moves hero B on; once its motion is done (sound 0x53), sends hero B and then hero A back
 * to their home positions (data->target, in pixels) at speed 0x400, each in its standing pose
 * (0x2002, or 0x204F when it has a pose index) facing the way its span says, and leaves both
 * waiting in enter_finish_rebuild for the walk to end.
 */
void pair_scan_hero_pair_place_both_finish_alt(struct HeroBody *body)
{
    struct HeroBody *bodyA;
    struct Hero *heroB;
    struct HeroBody *bodyB;
    struct HeroData *data;
    s32 t;
    s32 homeX;
    s32 homeY;
    s32 homeH;
    s16 *span;

    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    state_stack_advance_progress((struct Actor *)bodyB);
    if (heroB->body.flags & HERO_FLAG_MOTION_DONE)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            data = bodyB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets((struct Actor *)bodyB, homeX, homeY, homeH, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = &bodyB->span.a)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            data = bodyA->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets((struct Actor *)bodyA, homeX, homeY, homeH, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = &bodyA->span.a)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }
    }
}

/* Waits for hero A's body to finish its motion. Once hero A's flag 0x20 is set, it releases the slot-0x2E
   value, sets hero A to the wait-for-place animation (0xA, 0x2035) unless it is in a locked mode, and hands
   the body over to hero_a_sprite_active_place_finish. */
void hero_pair_anim_a_wait(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xA, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = (void (*)(struct HeroBody *))hero_a_sprite_active_place_finish;
    }
}

/* Pair pose A: when hero A's sprite has finished its animation, starts the drawn pose (action 8,
 * anim 0x2034) if hero A is in an active mode, then moves the pair on to hero_pair_finish_place_both. */
void hero_pair_pose_a_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_finish_place_both;
    }
}

/* Steps hero B's motion. Once hero B's flag 0x20 is set (its motion has finished), hands body on to
 * hero_b_step_rate_16_when_a_idle. */
void hero_b_wait_idle(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];

    step_motion((struct Actor *)(&hero_b->body));
    if ((hero_b->body.flags & 0x20) != 0)
    {
        body->state = hero_b_step_rate_16_when_a_idle;
    }
}

/* Starts the pose for both heroes of the pair: reads the pose value from the party record, gives the
   partner and both heroes the same animation, partner and frame, and resets their counters. Then it
   hands over to hero_pair_pose_b_mode and schedules the partner's pose task. Returns 1. */
u32 hero_pair_init_pose_partner(struct HeroBody *body)
{
    struct HeroData *data;
    u8 *poseRecord;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    void *anim;

    poseRecord = gParty - ((((body->data->poseIndex << 4) - body->data->poseIndex) << 2) + 0x3C);
    data = body->data;
    data->poseValue = *(u16 *)(poseRecord + 0x2A);
    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    heroB->partner = partner;
    heroA->partner = partner;
    anim = body->anim;
    heroB->anim = anim;
    heroA->anim = anim;
    partner->unk50 = 0;
    heroB->unk50 = 0;
    heroA->unk50 = 0;
    partner->frame = 0x100;
    heroB->frame = 0x100;
    heroA->frame = 0x100;
    body->state = hero_pair_pose_b_mode;
    heroB->count = 0;
    heroA->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

/* Sets up the hero pair for the pose mode: sets the party flags in the world mode, places both heroes
   at their targets beside the tracked object, starts their motion and their pose, sets each sprite's
   flip from its span, and hands over to hero_a_anim_reset_mirror. */
void hero_pair_pose_b_mode(struct HeroBody *body)
{
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 noPose;
    s16 *span;

    gWorld->unk0E = 3;
    gWorld->mode.bits.hi2 =
        (((struct PartyFlagsLow6 *)&gParty[0xB])->low6 & 1)
        + (((struct PartyFlagsHigh6 *)&gParty[0xD])->high6 & 1) * 2;
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    partner = body->partner;
    noPose = -1;
    set_slot_value(0x53, noPose);

    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
    {
        place_targets((struct Actor *)body_b, (s16)obj_last_x(tracked_obj()) + 0xC, (s16)obj_last_y(tracked_obj()) + 0x64, 0, noPose);
        set_motion_start((struct Actor *)body_b, 0x200);
    }
    body_b->centerY = ((partner->targetY / 0x100) << 16) | (u16)(body_b->targetY / 0x100);
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &body_b->span.a)[0] >= span[1];
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        body_b->state = 0;
        enter_finish_rebuild((struct Actor *)body_b);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        place_targets((struct Actor *)body_a, (s16)obj_last_x(tracked_obj()) + 0x50, (s16)obj_last_y(tracked_obj()) + 0x64, 0, -1);
        set_motion_start((struct Actor *)body_a, 0x200);
    }
    body_a->centerY = ((partner->targetY / 0x100) << 16) | (u16)(body_a->targetY / 0x100);
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &body_a->span.a)[0] >= span[1];
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    body->state = hero_a_anim_reset_mirror;
}
