/* Hero A's jitter placement near the partner, with its jitter steps and the pair's pose setup. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/hero_cc_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_span.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/pose_flag_bits.h"
#include "structs.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/jitter_place.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "hero/pair_scan.h"

extern struct Sys gSys;

extern struct World *gWorld;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit the motion steppers set once the body has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* Once hero A is idle (state 0), give hero B its default rate and clear its
   active flag if B is on the field, then switch this body to hero B's
   active animation. */
void hero_b_set_rate_if_idle(struct HeroBody *body)
{
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *bodyA;
    struct HeroBody *bodyB;
    s32 aState;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    aState = (s32)bodyA->state;
    if (aState == 0)
    {
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            bodyB->progress = aState;
            ((struct HeroFlagBits *)&bodyB->flags)->active = 0;
        }
        body->state = hero_b_active_anim_pair;
    }
}

/* State step: advances hero B's progress; once that step is done (flags bit 5) it plays sound 0xAF,
   starts hero B's action 1 (0x2063) and puts hero A (if active) back in action 0, unflipped, then
   goes on in hero_b_anim_a_and_rate. */
void hero_b_active_anim_pair(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 1, 0x2063, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = hero_b_anim_a_and_rate;
    }
}

/* Once hero B's sprite sets flag bit 3 (its animation ended): B (if active) starts action 0xA
   (0x2063) and a new progress over 20 frames (0x4000 / 20 a frame), and this body goes on in
   hero_b_pair_step_1948. */
void hero_b_anim_a_and_rate(struct HeroBody *body)
{
    struct Hero *hero_b;
    struct HeroBody *body_b;

    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xA, 0x2063, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = hero_b_pair_step_1948;
    }
}

/* Hero B steps in the pair: frame and layer values when the step starts, a body part and pose on
   the B key inside the window, the reached step or the A/B keys end it; then the rate for the
   next state. */
void hero_b_pair_step_1948(struct HeroBody *body)
{
    struct HeroBody *hero_a;
    struct HeroBody *hero_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_start;
    u32 mode_bits;
    void (*next_state)(struct HeroBody *);

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_start = 0;
    state_stack_advance_progress((struct Actor *)hero_b);

    if (hero_b->progress < step_end)
    {
        ((struct HeroActiveBits *)&hero_b->flags)->active = 0;
    }

    if ((HERO_WORK(hero_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_b, step_start))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(hero_b, step_start, step_end))
    {
        set_body_part((struct SpriteObj *)hero_b, 2, 0, 0x14, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(3, hero_b, 0, -0x28);
            obj_free_parts((struct SpriteObj *)hero_b);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(hero_a, hero_b, partner);
                else
                    body_speed_100(hero_a, hero_b, partner);
                display_flush();
            }
            HERO_WORK(hero_b)->timing = (HERO_WORK(hero_b)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(hero_b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_b, step_end))
    {
        world_mode_set_bit5();
        HERO_WORK(hero_b)->timing = (HERO_WORK(hero_b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)hero_b);
        goto after_zero;
    }

    if (hero_b->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(hero_b)->timing = (HERO_WORK(hero_b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(hero_a, hero_b, partner);
    else
        body_speed_100(hero_a, hero_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)hero_b);
    body_set_pose(6, hero_b, 0, -0x28);

after_zero:
    {
        s32 tmode = HERO_WORK(hero_b)->timing >> 12;
        if (tmode != 0 && step_in_window(hero_b, step_start, step_end) && tmode > 1)
        {
            HERO_WORK(hero_b)->timing &= 0xFFF;
            next_state = hero_b_set_step_rate_and_release;
            body->state = next_state;
            next_state(body);
            return;
        }
    }

    if ((hero_b->flags & 0x20) == 0)
        return;

    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        sprite_set_action((struct SpriteObj *)hero_b, 6, 0x2063, 0);
        hero_b->sprite->flags.bits.mode = 1;
    }
    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        hero_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 7);
        hero_b->progress = 0;
        ((struct HeroActiveBits *)&hero_b->flags)->active = 0;
    }
    body->state = hero_a_active_fx_anim_next;
}


/* Attack step: waits for hero B's timed progress to finish. Then plays sound 0x7E, starts hero A's
 * action 9 (art 0x2034) if it can still act, spawns effect 0 on hero A and moves on to
 * hero_b_slot_anim_rate_next. */
void hero_a_active_fx_anim_next(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x7E, -1);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 9, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
        body->state = hero_b_slot_anim_rate_next;
    }
}

/* Attack step: once hero B's animation has ended, plays sound 0xAF and, if hero B can still act,
 * starts its action 7 (art 0x2063) and a 35-frame timed progress (rate 0x4000 / 35). Then
 * hero_a_follow_partner_target waits for that progress to finish. */
void hero_b_slot_anim_rate_next(struct HeroBody *body)
{
    struct Hero *hero_b;
    struct HeroBody *body_b;

    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0xAF, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 7, 0x2063, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 35);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_a_follow_partner_target;
    }
}

/*
 * Waits for hero B's timed progress to finish. Then plays sound 0x7E and effect 0 on hero A,
 * and, if hero A can still act, sends it to 10 px left of the target (body->partner) and starts
 * its looping action 0xA. visible_place_hero_a_active_link_partner hits the target on arrival.
 */
void hero_a_follow_partner_target(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *target;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    target = body->owner;
    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x7E, -1);
        effect_spawn_at(0, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            place_targets((struct Actor *)body_a, target->baseX / 0x100 + target->ofsX - 0xA,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xA, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = visible_place_hero_a_active_link_partner;
    }
}

/* Attack step: once hero A has finished moving next to the target (body->partner), plays sound
   0x63 and hits the target (resolve_contact_action), counting the hit. Spawns effect 0x6E3 on the
   target if it is still standing, starts hero A's action 0xB and moves on to
   hero_a_visible_place_on_target. */
void visible_place_hero_a_active_link_partner(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *target;
    s32 x;
    s32 y;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    target = body->owner;
    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)target, 0, 0, 0x0803008B);
        body_a->count = body_a->count + 1;
        /* still has hp, or can't be defeated */
        if (target->part->hp > 0 || (target->part->unk111 & 2) != 0)
        {
            x = target->baseX / 0x100 + target->ofsX + 4;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6E3, x, y, 0x10, (struct Actor *)target);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xB, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = hero_a_visible_place_on_target;
    }
}

/* Attack step after the hit: once hero A's action has ended, a hero A standing on the ground
   (targetZ 0) that can still act gets hero_pair_place_and_finish as its own state. A hero A in the
   air hops back to 58 px left of its target, 8 px above it, at speed 0x500 (if it can still act),
   and this body moves on to hero_a_wide_step_finish. */
void hero_a_visible_place_on_target(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if (body_a->baseZ == 0)
        {
            if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
                body_a->state = hero_pair_place_and_finish;
        }
        else
        {
            if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
            {
                place_targets((struct Actor *)body_a, body_a->baseX / 0x100 + body_a->ofsX - 0x3A,
                              body_a->baseY / 0x100 + body_a->ofsY, 0, -1);
                body_a->arcHeight = body_a->baseZ / 0x100 + 8;
                set_motion_offsets((struct Actor *)body_a, 0x500);
            }
            HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
            body->state = hero_a_wide_step_finish;
        }
    }
}



/* Steps hero A's motion. When it passes the point wideHi / wideLo of the way (0x4000 = all of it),
   hero A starts action 6; when the motion has finished, action 8 and effect 0x33 at its position,
   and the state goes on with hero_a_sprite_active_anim8_to_2520. */
void hero_a_wide_step_finish(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct ActorPart *data;
    s32 passed;
    register s32 point asm("r2");
    s32 progress;
    u32 lo;
    u32 hi;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    step_motion((struct Actor *)body_a);
    lo = body_a->dhStep;
    hi = body_a->ground;
    point = MATH_ROUTINE(s32 (*)(u32, u32), iwram_div)(hi << 14, lo);
    /* this frame's step went from at most point to at least point */
    if (HERO_WORK(body_a)->step <= point)
    {
        progress = body_a->progress;
        passed = 1;
        if (progress >= point)
            goto done;
    }
    passed = 0;
done:
    if (passed)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
            if (data->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
    }
    if ((body_a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2000, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        effect_spawn_at(0x33, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
        body->state = hero_a_sprite_active_anim8_to_2520;
    }
}

// State callback (body is unused): once hero A's sprite has flag 8 set, both heroes (A first, each
// only in body mode 2 or 4) are put at their data's target (8.8 fixed point), start moving at
// speed 0x400, take the standing action (0x2002 unposed, 0x204F posed) facing along their span,
// and hand over to finish_rebuild_checked.
void hero_pair_place_and_finish(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 tx;
    s32 ty;
    s32 th;
    s32 x;
    s32 y;
    s32 h;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        // Hero A: place at the target and start moving.
                  if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            data = body_a->part;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            th = data->targetH;
            if (th < 0)
                th += 0xFF;
            h = th >> 8;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        // Standing action, mirrored when span.a >= span.b.
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_a)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }

        // Hero B: the same.
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            data = body_b->part;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            th = data->targetH;
            if (th < 0)
                th += 0xFF;
            h = th >> 8;
            place_targets((struct Actor *)body_b, x, y, h, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* Hero B (if it is active on the field) takes action 2 (0x2063) with sprite mode 1 and starts a new
   progress over 2 frames (rate 0x4000 / 2); the state goes on with hero_b_active_set_a_step_rate. */
void hero_b_set_step_rate_and_release(struct HeroBody *body)
{
    struct Hero *hero_b;
    struct HeroBody *body_b;

    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if (HERO_MODE_ACTIVE(hero_b->body.mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2063, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = hero_b_active_set_a_step_rate;
}

/* Steps hero B's progress; once it has finished, sets slot 0x7C (set_slot_value), restarts an
   active hero A's progress over 24 frames (rate 0x4000 / 0x18), keeps the low 12 bits of A's
   timer and goes on with hero_a_step_c2850. */
void hero_b_active_set_a_step_rate(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x7C, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x18);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = hero_a_step_c2850;
    }
}

/* Hero A steps while the world mode bits 6-7 are set: sprite height from the progress, frame and
   layer values at the start of the step, a body part and pose on the A key, then the next state. */
void hero_a_step_c2850(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 end;
    s32 zero;
    s32 full;
    u32 mode_hi;
    void (*fn)(struct HeroBody *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    end = 0x4000;
    zero = 0;
    full = 0x4000;
    state_stack_advance_progress((struct Actor *)heroA);
    heroA->sprite->scale = 0x110 - heroA->progress / 0x40;

    if ((gWorld->mode.byte & 0xC0) == 0)
        goto flags;

    if (heroA->progress < end)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if ((gWorld->mode.byte & 0xC0) != 0 && step_reached(heroA, 0))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, zero, full))
    {
        mode_hi = gWorld->mode.byte & 0xC0;
        if (mode_hi == 0x80)
            set_body_part((struct SpriteObj *)heroA, 1, 0x18, 0, 0);
        else if (mode_hi == 0x40)
            set_body_part((struct SpriteObj *)heroA, 0xFF000000, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(7, heroA, 0x16, 0);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, end))
    {
        world_mode_set_bit4();
        HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroA);
        goto after_zero;
    }

    if (heroA->progress > end)
        goto after_zero;

    if (!((gSys.keys[1].pressed & 1) || (gSys.keys[1].pressed & 3)))
        goto after_zero;

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, 0x16, 0);

after_zero:
    {
        s32 tmode = HERO_WORK(heroA)->timing >> 12;
        if (tmode != 0 && step_in_window(heroA, zero, full) && tmode > 1)
        {
            HERO_WORK(heroA)->timing &= 0xFFF;
            fn = hero_pair_mode_and_ready_anims;
            body->state = fn;
            fn(body);
            return;
        }
    }

flags:
    if ((heroA->flags & 0x20) == 0)
        return;
    heroA->sprite->scale = 0x100;
    if (HERO_MODE_ACTIVE(heroA->mode))
    {
        sprite_set_action((struct SpriteObj *)heroA, 2, 0x2034, 0);
        heroA->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(heroB->mode))
    {
        sprite_set_action((struct SpriteObj *)heroB, 0xC, 0x2063, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    body->state = hero_b_sprite_active_anim3_to_2f20;
}

/* HeroSprite.flags bit set when the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* Once hero B's animation has finished: sound 0xAF, an active hero B plays action 0xB (0x2063), and
   an active hero A gets a fresh step of 10 frames (rate 0x4000 / 10, progress 0). Hero A's step marks
   (timer bits 12-15) are cleared and hero_a_step_window_2fec runs the step. */
void hero_b_visible_anim_b_rate_a(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    if ((heroB->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(heroB->mode))
        {
            sprite_set_action((struct SpriteObj *)heroB, 0xB, 0x2063, 0);
            heroB->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            heroA->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xA);
            heroA->progress = 0;
            ((struct HeroFlagBits *)&heroA->flags)->active = 0;
        }
        HERO_WORK(heroA)->timing = HERO_WORK(heroA)->timing & 0xFFF;
        body->state = hero_a_step_window_2fec;
    }
}

/* Hero A steps through the window: frame and layer values at the marks around the end of the
   step, a body part and pose for hero B on the B key, then the partner target, height and the
   next state. */
void hero_a_step_window_2fec(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepMid;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    s32 height;
    u32 modeBits;
    void (*fn)(struct HeroBody *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    stepMid = 0x4000;
    state_stack_advance_progress((struct Actor *)heroA);
    rate = (s16)heroA->motionStart;
    leadStep = stepEnd - (((rate << 2) + rate) << 1);
    stepLo = stepEnd - (rate << 3);
    stepEnd += rate << 1;

    if (heroA->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, leadStep))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, stepLo, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroB, 2, 0x14, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, heroB, 0, -0x28);
            obj_free_parts((struct SpriteObj *)heroB);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepEnd))
    {
        world_mode_set_bit5();
        HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroB);
        goto after_zero;
    }

    if (heroA->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroB);
    body_set_pose(6, heroB, 0, -0x28);

after_zero:
    {
        s32 timerMode = HERO_WORK(heroA)->timing >> 12;
        if (timerMode != 0 && step_in_window(heroA, stepMid, stepEnd) && timerMode > 1)
        {
            HERO_WORK(heroA)->timing &= 0xFFF;
            fn = hero_a_place_on_partner_offset;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    set_slot_value(0x7D, -1);
    modeBits = heroA->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        targetX = partner->baseX / 0x100 + partner->ofsX - 10;
        targetY = partner->baseY / 0x100 + partner->ofsY + 3;
        targetZ = partner->baseZ / 0x100 + partner->ofsZ - 0x15;
        place_targets((struct Actor *)heroA, targetX, targetY, targetZ, -1);
        if ((u8 *)partner == (u8 *)partner->part + 8)
        {
            height = partner->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)partner, 0);
            height = partner->unk47;
        }
        height += partner->baseZ / 0x100;
        height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x19, height * height / 0x40 - 5);
        heroA->arcHeight = height;
        set_motion_offsets((struct Actor *)heroA, 0x600);
    }
    modeBits = heroA->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action((struct SpriteObj *)heroA, 4, 0x2034, 0);
        heroA->sprite->flags.bits.mode = 0;
    }
    HERO_WORK(heroA)->timing &= 0xFFF;
    body->state = hero_a_step_sprite_anim5_to_3754;
}


/* Moves hero A until its motion is done, then resolves its contact with the partner: plays sound
   slot 0x63, resets its scale, spawns effect 0x6E3 on the partner if it is showing (display
   timer or flags111 bit 1), and, if A is active, sends it to a spot just off its home position
   and plays its action 5 before handing over to hero_a_active_fx_anim_ready. */
void hero_a_active_link_place_finish(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *partner = body->owner;

    step_motion((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x0403018B);
        body_a->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            /* 24.8 fixed point to whole units */
            s32 x = partner->baseX / 0x100 + partner->ofsX + 4;
            s32 y = partner->baseY / 0x100 + partner->ofsY;

            effect_spawn_at(0x6E3, x, y, 0x10, (struct Actor *)partner);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            place_targets((struct Actor *)body_a, body_a->part->targetX / 0x100 + 9, body_a->part->targetY / 0x100 + 0x10,
                          body_a->part->targetH / 0x100, -1);
            body_a->arcHeight = body_a->baseZ / 0x100 + 0x20;
            set_motion_offsets((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = hero_a_active_fx_anim_ready;
    }
}

/* Moves hero A along the hop hero_a_active_link_place_finish started; when it lands, plays sound
   0x2E and spawns effect 0x1E where A stands, gives A (if active) action 8 of sprite 0x2034 and
   hands over to hero_pair_place_and_finish_alt. */
void hero_a_active_fx_anim_ready(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    step_motion((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        /* 24.8 fixed point to whole units */
        effect_spawn_at(0x1E, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = hero_pair_place_and_finish_alt;
    }
}

/* Once hero A's animation has finished, sends each active hero (A first, then B) back to its home
   spot, gives it its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_pair_place_and_finish_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            /* home position, 24.8 fixed point to whole units */
            place_targets((struct Actor *)body_a, body_a->part->targetX / 0x100, body_a->part->targetY / 0x100,
                          body_a->part->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            {
                struct Sprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_a->sprite;
                mirror = 0;
                span = &HERO_WORK(body_a)->span.a;
                if (!(span[0] < span[1]))
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = NULL;
            enter_finish_rebuild((struct Actor *)body_a);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, body_b->part->targetX / 0x100, body_b->part->targetY / 0x100,
                          body_b->part->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            {
                struct Sprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_b->sprite;
                mirror = 0;
                span = &HERO_WORK(body_b)->span.a;
                if (!(span[0] < span[1]))
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = NULL;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* Sets the top two bits of the world's mode byte and hero A's sprite field 0x06 to 0x100, plays
   action 3 of sprite 0x2034 on hero A and action 0xC of sprite 0x2063 on hero B (each in play mode 1,
   if that hero is active), then hands over to hero_b_sprite_active_anim3_to_3bec. */
void hero_pair_mode_and_ready_anims(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    s32 mode;

    mode = gWorld->mode.byte;
    mode |= 0xC0;
    gWorld->mode.byte = mode;
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    body_a->sprite->scale = 0x100;
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 3, 0x2034, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 0xC, 0x2063, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    body->state = hero_b_sprite_active_anim3_to_3bec;
}

/* Once hero B's animation has finished: plays sound 0xAF, gives B (if active) action 0xB of sprite
   0x2063, restarts A's progress (if A is active) at a rate that runs it out in 10 frames, keeps the
   low 12 bits of A's timer and hands over to hero_a_walk_to_partner_3cb8. */
void hero_b_visible_anim_b_rate_a_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2063, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            /* 0x4000 is a whole run, spread over 10 frames */
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xA);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = hero_a_walk_to_partner_3cb8;
    }
}



/* Hero A walks to the partner: frame and layer values at the marks before the end of the step,
   a body part and pose for hero B on the B key, then the partner target and the next state. */
void hero_a_walk_to_partner_3cb8(struct HeroBody *body)
{
    struct HeroBody *hero_a;
    struct HeroBody *hero_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_start;
    s32 rate;
    s32 lead10;
    s32 lead8;
    s32 x;
    s32 y;
    s32 z;
    u32 mode_bits;
    void (*next_state)(struct HeroBody *);

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_start = 0x4000;
    state_stack_advance_progress((struct Actor *)hero_a);
    rate = (s16)hero_a->motionStart;
    lead10 = step_end - (((rate << 2) + rate) << 1);
    lead8 = step_end - (rate << 3);
    step_end += rate << 1;

    if (hero_a->progress < step_end)
    {
        ((struct HeroActiveBits *)&hero_a->flags)->active = 0;
    }

    if ((HERO_WORK(hero_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(hero_a, lead8, step_end))
    {
        set_body_part((struct SpriteObj *)hero_b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, hero_b, 0, -0x28);
            obj_free_parts((struct SpriteObj *)hero_b);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(hero_a, hero_b, partner);
                else
                    body_speed_100(hero_a, hero_b, partner);
                display_flush();
            }
            HERO_WORK(hero_a)->timing = (HERO_WORK(hero_a)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(hero_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a, step_end))
    {
        world_mode_set_bit5();
        HERO_WORK(hero_a)->timing = (HERO_WORK(hero_a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)hero_b);
        goto after_zero;
    }

    if (hero_a->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(hero_a)->timing = (HERO_WORK(hero_a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(hero_a, hero_b, partner);
    else
        body_speed_100(hero_a, hero_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)hero_b);
    body_set_pose(6, hero_b, 0, -0x28);

after_zero:
    {
        s32 timer_mode = HERO_WORK(hero_a)->timing >> 12;
        if (timer_mode != 0 && step_in_window(hero_a, step_start, step_end) && timer_mode > 1)
        {
            HERO_WORK(hero_a)->timing &= 0xFFF;
            next_state = hero_a_jitter_place_near_partner;
            body->state = next_state;
            next_state(body);
            return;
        }
    }

    if ((hero_a->flags & 0x20) == 0)
        return;

    set_slot_value(0x7D, -1);
    mode_bits = hero_a->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        x = partner->baseX / 0x100 + ((s8)partner->ofsX) - 10;
        y = partner->baseY / 0x100 + ((s8)partner->ofsY) + 3;
        z = partner->baseZ / 0x100 + ((s8)partner->ofsZ) - 0x15;
        place_targets((struct Actor *)hero_a, x, y, z, -1);
        set_motion_start((struct Actor *)hero_a, 0x600);
    }
    mode_bits = hero_a->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        sprite_set_action((struct SpriteObj *)hero_a, 5, 0x2034, 0);
        hero_a->sprite->flags.bits.mode = 0;
    }
    body->state = hero_a_active_link_place_finish_alt;
}

/* Hero A's jump has landed on the partner: resolve the hit (count it, spark effect 0x6F7 on the
   partner if it is still standing or busy), then, if hero A is still in play, send it jumping back to
   its home position (action 5) and go on to hero_a_active_fx_anim_ready_alt. */
void hero_a_active_link_place_finish_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *partner = body->owner;

    step_motion((struct Actor *)body_a);
    if ((body_a->flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x0403018B);
        body_a->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            s32 sparkX = partner->baseX / 0x100 + partner->ofsX + 6;
            s32 sparkY = partner->baseY / 0x100 + partner->ofsY;

            effect_spawn_at(0x6F7, sparkX, sparkY, 0x14, (struct Actor *)partner);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            place_targets((struct Actor *)body_a, body_a->part->targetX / 0x100 + 9, body_a->part->targetY / 0x100 + 0x10,
                          body_a->part->targetH / 0x100, -1);
            body_a->arcHeight = body_a->baseZ / 0x100 + 0x20;
            set_motion_offsets((struct Actor *)body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = hero_a_active_fx_anim_ready_alt;
    }
}

/* Hero A's jump back home: moves hero A until the motion is done (flags 0x20), then plays the landing
   sound 0x2E and effect 0x1E at its feet, takes landing action 8 (images 0x2034) in play mode 1 if it is
   still in play (mode 2 or 4), and goes on to hero_pair_place_and_finish_alt2. */
void hero_a_active_fx_anim_ready_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    step_motion((struct Actor *)body_a);
    if ((body_a->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        effect_spawn_at(0x1E, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = hero_pair_place_and_finish_alt2;
    }
}

// State callback (body is unused): once hero A's sprite has flag 8 set, both heroes (A first, each
// only in body mode 2 or 4) are put at their data's target (8.8 fixed point), start moving at
// speed 0x400, take the standing action (0x2002 unposed, 0x204F posed) facing along their span,
// and hand over to finish_rebuild_checked.
void hero_pair_place_and_finish_alt2(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        // Hero A: place at the target and start moving.
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            place_targets((struct Actor *)body_a, body_a->part->targetX / 0x100, body_a->part->targetY / 0x100,
                          body_a->part->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        // Standing action, mirrored when span.a >= span.b.
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            {
                struct Sprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_a->sprite;
                mirror = 0;
                span = &HERO_WORK(body_a)->span.a;
                if (span[0] >= span[1])
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }

        // Hero B: the same.
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            place_targets((struct Actor *)body_b, body_b->part->targetX / 0x100, body_b->part->targetY / 0x100,
                          body_b->part->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            {
                struct Sprite *sprite;
                s16 *span;
                s32 mirror;

                sprite = body_b->sprite;
                mirror = 0;
                span = &HERO_WORK(body_b)->span.a;
                if (span[0] >= span[1])
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* HeroBody.timer bits 0-11 count how often the current move has repeated; the upper bits are flags. */
#define HERO_TIMER_COUNT_MASK 0xFFF
/* (x, y) jitter of hero A for the first repeats, indexed by the repeat count. */
extern s8 gJitterTable1[];
/* Box for the later repeats' random jitter: two corners (x0, y0, x1, y1). */
extern s8 gJitterRange1[];

u32 mt19937_next(void);
u32 rand_below(u32 range, u32 rnd);

/* Spawns effect 0x2FE6 at hero A and sends hero A jumping (speed 0x600, pose 0x2034) to just beside and
   below the partner's top; the jump's height is the partner's top height plus 0x90 / (h * h / 0x40 + 12).
   Clears hero A's flag bits above the repeat count, then goes on to hero_a_step_window_c491c. */
void hero_a_place_on_partner_offset(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->owner;
    s32 height;

    effect_spawn_at(0x2FE6, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100 + 8, (struct Actor *)body_a);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets((struct Actor *)body_a,
                      (partner->baseX / 0x100) + partner->ofsX - 10,
                      (partner->baseY / 0x100) + partner->ofsY + 3,
                      (partner->baseZ / 0x100) + partner->ofsZ - 0x15,
                      -1);
        /* the partner's own top: its offset when it is its data's main body, else its frame's */
        if (partner == (struct HeroBody *)((u8 *)partner->part + 8))
        {
            height = partner->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)partner, 0);
            height = partner->unk47;
        }
        height += partner->baseZ / 0x100;
        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x90, (height * height) / 0x40 + 0xc);
        body_a->arcHeight = height;
        set_motion_offsets((struct Actor *)body_a, 0x600);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 4, 0x2034, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    HERO_WORK(body_a)->timing &= HERO_TIMER_COUNT_MASK;
    body->state = hero_a_step_window_c491c;
}


/* Reset the contact bits and scale, then start the contact action on the partner. */
static inline s32 link_partner(struct HeroBody *a, struct HeroBody *partner, u32 cb)
{
    ((struct HeroCcBits *)&a->cc)->low = 0;
    a->scale = 0x100;
    return resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)partner, 0, 0, cb);
}

/* Hero A steps through the timing window: frames and poses change at the window marks,
   the A key in the window sets a pose, a window hit links the partner and spawns an effect,
   then the sprite's end flag moves the hero to its next state. */
void hero_a_step_window_c491c(struct HeroBody *body)
{
    struct Hero *heroAObj;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 lead6;
    u32 cb;
    s32 link;

    heroAObj = gWorld->slots[HERO_SLOT_A];
    heroA = &heroAObj->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    end = 0x4000;
    full = 0x4000;
    step_motion((struct Actor *)heroA);
    rate = (s16)heroA->motionStart;
    lead10 = end - (((rate << 2) + rate) << 1);
    lead6 = end - (((rate << 1) + rate) << 1);
    end += rate << 2;

    if (heroA->progress < end)
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, lead6, end))
    {
        set_body_part((struct SpriteObj *)heroA, 1, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, heroA, 0x14, -0x14);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, end))
    {
        world_mode_set_bit4();
        HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroA);
        goto after_zero;
    }

    if (heroA->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, 0x14, -0x14);

after_zero:
    {
        s32 tmode = HERO_WORK(heroA)->timing >> 12;

        if (tmode != 0 && step_in_window(heroA, full, end))
        {
            if (tmode > 1)
            {
                cb = 0x0403038B;
                link = link_partner(heroA, partner, cb);
            }
            else
            {
                cb = 0x0403028B;
                link = link_partner(heroA, partner, cb);
            }
            heroA->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update((struct Actor *)heroA);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E7A, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct Actor *)partner);
            else
                effect_spawn_at(0x6F7, heroA->posX / 0x100 + 4, heroA->posY / 0x100, heroA->posZ / 0x100 + 0x14, (struct Actor *)partner);
            HERO_WORK(heroA)->timing &= 0xFFF;
            ((struct HeroFlagBits *)&heroA->flags)->active = 1;
        }
    }

    if ((heroA->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 5, 0x2034, 0);
            heroA->sprite->flags.bits.mode = 0;
        }
        HERO_WORK(heroA)->timing &= 0xFFF;
        body->state = hero_a_step_pose_c5054;
    }
}

/* Hero A step with pose: the marks of the step set the window for hero A's pose on the A key, then
   at the end of the step it links the partner, sets hero A's pose and place targets, and hands
   over to hero_a_active_fx_anim_ready_b. */
void hero_a_step_pose_c5054(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead10;
    s32 lead6;
    u32 linkCb;
    s32 linked;

    hero_a = gWorld->slots[HERO_SLOT_A];
    heroA = &hero_a->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    stepStart = 0x4000;
    step_motion((struct Actor *)heroA);
    rate = (s16)heroA->motionStart;
    lead10 = stepEnd - (((rate << 2) + rate) << 1);
    lead6 = stepEnd - (((rate << 1) + rate) << 1);
    stepEnd += rate << 2;

    if (heroA->progress < stepEnd)
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, lead6, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroA, 1, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, heroA, 0x14, -0x14);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepEnd))
    {
        world_mode_set_bit4();
        HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroA);
        goto after_zero;
    }

    if (heroA->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, 0x14, -0x14);

after_zero:
    {
        s32 tmode = HERO_WORK(heroA)->timing >> 12;

        if (tmode != 0 && step_in_window(heroA, stepStart, stepEnd))
        {
            if (tmode > 1)
            {
                linkCb = 0x0403038B;
                linked = link_partner(heroA, partner, linkCb);
            }
            else
            {
                linkCb = 0x0403028B;
                linked = link_partner(heroA, partner, linkCb);
            }
            heroA->count++;
            if (!(linkCb & 0x10000) && linked == 1)
            {
                obj_slot_update((struct Actor *)heroA);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E7A, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct Actor *)partner);
            else
                effect_spawn_at(0x6F7, heroA->posX / 0x100 + 4, heroA->posY / 0x100, heroA->posZ / 0x100 + 0x14, (struct Actor *)partner);
            HERO_WORK(heroA)->timing &= 0xFFF;
            ((struct HeroFlagBits *)&heroA->flags)->active = 1;
        }
    }

    if (step_reached(heroA, 0x4000))
        set_slot_value(0x55, -1);

    if ((heroA->flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 5, 0x2034, 0);
            heroA->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            struct ActorPart *data = heroA->part;

            place_targets((struct Actor *)heroA, data->targetX / 0x100 + 9, data->targetY / 0x100 + 0x10, data->targetH / 0x100, -1);
            heroA->arcHeight = heroA->baseZ / 0x100 + 0x20;
            set_motion_offsets((struct Actor *)heroA, 0x400);
        }
        body->state = hero_a_active_fx_anim_ready_b;
    }
}

/* Attack step: runs hero A's motion; once it has arrived, plays sound 0x2E, spawns effect 0x1E at
 * hero A, starts its action 7 (art 0x2034) if it can still act, and moves on to
 * hero_pair_place_and_finish_alt3. */
void hero_a_active_fx_anim_ready_b(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero->body;
    s32 x;
    s32 y;
    s32 z;

    step_motion((struct Actor *)body_a);
    if ((hero->body.flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        x = body_a->posX / 0x100;
        y = body_a->posY / 0x100;
        z = body_a->posZ / 0x100;
        effect_spawn_at(0x1E, x, y, z, (struct Actor *)body_a);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 7, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = hero_pair_place_and_finish_alt3;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, send both heroes (A first,
 * then B) walking back to the home positions stored in their HeroData at speed 0x400.
 * Each hero on the field gets the walk action (0x204F if it has a pose, else 0x2002),
 * faces the way it walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_and_finish_alt3(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct ActorPart *home;
    struct Sprite *sprite;
    struct HeroSpan *walk;
    s32 face_left;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            home = body_a->part;
            x = home->targetX / 0x100;
            y = home->targetY / 0x100;
            h = home->targetH / 0x100;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            face_left = 0;
            walk = &HERO_WORK(body_a)->span;
            if (walk->a >= walk->b)
                face_left = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = face_left;
            body_a->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            home = body_b->part;
            x = home->targetX / 0x100;
            y = home->targetY / 0x100;
            h = home->targetH / 0x100;
            place_targets((struct Actor *)body_b, x, y, h, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            face_left = 0;
            walk = &HERO_WORK(body_b)->span;
            if (walk->a >= walk->b)
                face_left = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = face_left;
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* Gives hero A its jitter for this repeat (from gJitterTable1 for the first four, random within
   gJitterRange1 after that), spawns effect 0x2FE6 at hero A, moves hero A to just beside and below
   the partner's top and gives it pose 0x2034, then goes on to hero_a_jitter_step_5ca4. */
void hero_a_jitter_place_near_partner(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->owner;
    s32 repeat;
    s32 jitter_x;
    s32 jitter_y;

    repeat = HERO_WORK(body_a)->timing & HERO_TIMER_COUNT_MASK;
    if (repeat <= 3)
    {
        hero_a->body.dy = gJitterTable1[repeat * 2];
        hero_a->body.dh = gJitterTable1[(HERO_WORK(body_a)->timing & HERO_TIMER_COUNT_MASK) * 2 + 1];
    }
    else
    {
        s8 *box = gJitterRange1;

        if (box[0] < box[2])
            jitter_x = box[0] + rand_below(box[2] - box[0], mt19937_next());
        else
            jitter_x = box[2] + rand_below(box[0] - box[2], mt19937_next());
        hero_a->body.dy = jitter_x;

        if (box[1] < box[3])
            jitter_y = box[1] + rand_below(box[3] - box[1], mt19937_next());
        else
            jitter_y = box[3] + rand_below(box[1] - box[3], mt19937_next());
        body_a->dh = jitter_y;
    }
    effect_spawn_at(0x2FE6, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100 + 8, (struct Actor *)body_a);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets((struct Actor *)body_a,
                      (partner->baseX / 0x100) + partner->ofsX - 10,
                      (partner->baseY / 0x100) + partner->ofsY + 3,
                      (partner->baseZ / 0x100) + partner->ofsZ - 0x15,
                      -1);
        set_motion_start((struct Actor *)body_a, 0x600);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 4, 0x2034, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & HERO_TIMER_COUNT_MASK;
    body->state = hero_a_jitter_step_5ca4;
}

/* Hero A's jitter step: its progress advances, and inside the jittered window (stepLo..stepEnd) the
   keys set the top nibble of its timer, a pending command (low 12 bits kept). A pending command with a
   high enough value links it to its partner (hero_a_jitter_link_partner); otherwise the step ends and
   the hero switches to the timer pose state. */
void hero_a_jitter_step_5ca4(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepMid;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    void (*fn)(struct HeroBody *);

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    stepMid = 0x4000;
    step_motion((struct Actor *)body_a);
    rate = (s16)body_a->motionStart;
    leadStep = stepEnd - (((rate << 2) + rate) << 1);
    stepLo = body_a->dy * rate + stepEnd;
    stepEnd += body_a->dh * rate;

    if (body_a->progress < stepEnd)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((HERO_WORK(body_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, leadStep))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, stepLo, stepEnd))
    {
        set_body_part((struct SpriteObj *)body_a, 1, 0, 0x14, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, body_a, 0x14, -0x14);
            obj_free_parts((struct SpriteObj *)body_a);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(body_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, stepEnd))
    {
        world_mode_set_bit4();
        HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        goto after_zero;
    }

    if (body_a->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, 0x14, -0x14);

after_zero:
    {
        s32 timerMode = HERO_WORK(body_a)->timing >> 12;
        if (timerMode != 0 && step_in_window(body_a, stepMid, stepEnd) && timerMode > 1)
        {
            HERO_WORK(body_a)->timing &= 0xFFF;
            fn = hero_a_jitter_link_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        HERO_WORK(body_a)->timing &= 0xFFF;
        body->state = hero_pair_timer_pose_6344;
    }
}

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* sprite_set_action ids for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F
/* Most jitter hits hero A repeats (0: no limit), indexed by World.phaseByte bits 6-7. */
extern const u8 gPhaseTable[];
extern s8 gJitterTable2[];
extern s8 gJitterRange2[];




/* Hero A's pair step: moves hero A by its jitter, then on the A key inside the window sets pose and
   timer mode 2, the end mark sets timer mode 1, and once the timer runs out the jitter link is
   taken. Otherwise it sets the link slots and, when hero A is active, spawns the contact effect
   at the partner and sets the next state. */
void hero_pair_timer_pose_6344(struct HeroBody *body)
{
    struct Hero *hero_a_hero;
    struct HeroBody *hero_a;
    struct HeroBody *hero_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_start;
    s32 rate;
    s32 lead10;
    s32 lo;
    s32 x;
    s32 y;
    void (*next_state)(struct HeroBody *);

    hero_a_hero = gWorld->slots[HERO_SLOT_A];
    hero_a = &hero_a_hero->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_motion((struct Actor *)hero_a);
    rate = (s16)hero_a->motionStart;
    lead10 = step_end - (((rate << 2) + rate) << 1);
    lo = hero_a->dy * rate + step_end;
    step_end += hero_a->dh * rate;
    step_start = 0x4000;

    if (hero_a->progress < step_end)
        ((struct HeroFlagBits *)&hero_a->flags)->active = 0;

    if ((HERO_WORK(hero_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(hero_a, lo, step_end))
    {
        set_body_part((struct SpriteObj *)hero_a, 1, 0, 0x14, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, hero_a, 0x14, -0x14);
            obj_free_parts((struct SpriteObj *)hero_a);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(hero_a, hero_b, partner);
                else
                    body_speed_100(hero_a, hero_b, partner);
                display_flush();
            }
            HERO_WORK(hero_a)->timing = (HERO_WORK(hero_a)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(hero_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a, step_end))
    {
        world_mode_set_bit4();
        HERO_WORK(hero_a)->timing = (HERO_WORK(hero_a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)hero_a);
        goto after_zero;
    }

    if (hero_a->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(hero_a)->timing = (HERO_WORK(hero_a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(hero_a, hero_b, partner);
    else
        body_speed_100(hero_a, hero_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)hero_a);
    body_set_pose(6, hero_a, 0x14, -0x14);

after_zero:
    {
        s32 timer_mode = HERO_WORK(hero_a)->timing >> 12;
        if (timer_mode != 0 && step_in_window(hero_a, step_start, step_end) && timer_mode > 1)
        {
            HERO_WORK(hero_a)->timing &= 0xFFF;
            next_state = hero_a_jitter_link_partner;
            body->state = next_state;
            next_state(body);
            return;
        }
    }

    if (step_reached(hero_a, 0x4000))
        set_slot_value(0x55, -1);

    if ((hero_a->flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&hero_a->cc)->low = 0;
        hero_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)hero_a, (struct PartnerObj *)partner, 0, 0, 0x0403048B);
        hero_a->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            x = partner->baseX / 0x100 + partner->ofsX + 6;
            y = partner->baseY / 0x100 + partner->ofsY;
            effect_spawn_at(0x70B, x, y, 0x14, (struct Actor *)partner);
        }
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            sprite_set_action((struct SpriteObj *)hero_a, 6, 0x2034, 0);
            hero_a->sprite->flags.bits.mode = 1;
        }
        body->state = hero_a_sprite_active_place_target;
    }
}

/* Hero pair state: once hero A's sprite animation has finished, hero A (while active on the field)
 * plays action 5 / 0x2034 with sprite mode 0 and jumps (speed 0x400) to 9 px right of and 16 px
 * below its data's target, its arc peaking 32 px above the target height; then goes on to
 * hero_a_active_step_fx_anim. */
void hero_a_sprite_active_place_target(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct ActorPart *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            /* the target is 8.8 fixed point */
            data = body_a->part;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = (fixedX >> 8) + 9;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = (fixedY >> 8) + 16;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = fixedH >> 8;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            fixedH = body_a->baseZ;
            if (fixedH < 0)
                fixedH += 0xFF;
            body_a->arcHeight = (fixedH >> 8) + 32;
            set_motion_offsets((struct Actor *)body_a, 0x400);
        }
        body->state = hero_a_active_step_fx_anim;
    }
}

/* Hero pair state: moves hero A along the jump hero_a_sprite_active_place_target started; when it
 * lands, plays sound 0x2E, spawns effect 0x1E where A stands, gives A (while active on the field)
 * action 7 / 0x2034 with sprite mode 1, and goes on to jitter_place_a_hero_pair_place_both_finish. */
void hero_a_active_step_fx_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    s32 fixedX;
    s32 fixedY;
    s32 fixedZ;
    s32 x;
    s32 y;
    s32 z;

    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        /* the position is 8.8 fixed point */
        fixedX = body_a->posX;
        if (fixedX < 0)
            fixedX += 0xFF;
        x = fixedX >> 8;
        fixedY = body_a->posY;
        if (fixedY < 0)
            fixedY += 0xFF;
        y = fixedY >> 8;
        fixedZ = body_a->posZ;
        if (fixedZ < 0)
            fixedZ += 0xFF;
        z = fixedZ >> 8;
        effect_spawn_at(0x1E, x, y, z, (struct Actor *)body_a);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 7, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = jitter_place_a_hero_pair_place_both_finish;
    }
}

/*
 * Hero pair state: once hero A's sprite animation has finished, for hero A and then hero B (each
 * only while active on the field) sends the hero to its data's target position (8.8 fixed point,
 * speed 0x400), sets the standing action (posed when it has a pose), faces it along its span,
 * clears its sprite mode and hands it to enter_finish_rebuild.
 */
void jitter_place_a_hero_pair_place_both_finish(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        /* hero A */
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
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
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_a)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }

        /* hero B */
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            data = body_b->part;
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
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* Hero A's link step: marks the partner as linked, jitters hero A (a fixed table for the first few frames, then random offsets within the jitter range), resolves the contact with the partner, spawns the spark effect when the partner is hit or grounded, and hands the body on to the place-or-next state. */
void hero_a_jitter_link_partner(struct HeroBody *body)
{
  struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
  struct HeroBody *body_a = &hero_a->body;
  struct HeroBody *partner = body->owner;
  struct ActorPart *data;
  s32 raw;
  s32 jitterIdx;
  s32 jx;
  s32 jy;
  s32 x;
  s32 y;
  s32 tx;
  s32 ty;
  ((struct HeroDataFlagBits *) (&partner->part->unk111))->partnerLinked = 1;
  raw = HERO_WORK(&hero_a->body)->timing + 1;
  HERO_WORK(&hero_a->body)->timing = raw;
  jitterIdx = raw & 0xFFF;
  if (jitterIdx <= 4)
  {
    hero_a->body.dy = gJitterTable2[jitterIdx * 2];
    hero_a->body.dh = gJitterTable2[((HERO_WORK(&hero_a->body)->timing & 0xFFF) * 2) + 1];
  }
  else
  {
    s8 *range = gJitterRange2;
    if (range[0] < range[2])
    {
      jx = range[0] + rand_below(range[2] - range[0], mt19937_next());
    }
    else
    {
      jx = range[2] + rand_below(range[0] - range[2], mt19937_next());
    }
    hero_a->body.dy = jx;
    if (range[1] < range[3])
    {
      jy = range[1] + rand_below(range[3] - range[1], mt19937_next());
    }
    else
    {
      jy = range[3] + rand_below(range[1] - range[3], mt19937_next());
    }
    body_a->dh = jy;
  }
  ((struct HeroCcBits *) (&body_a->cc))->low = 0;
  body_a->scale = 0x100;
  resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x0403058B);
  body_a->count++;
  data = partner->part;
  if ((data->hp > 0) || ((data->unk111 & 2) != 0))
  {
    tx = partner->baseX;
    if (tx < 0)
    {
      tx += 0xFF;
    }
    x = tx;
    x = (x >> 8) + partner->ofsX;
    ty = partner->baseY;
    if (ty < 0)
    {
      if (body_a)
      {
        ty += 0xFF;
      }
      else
      {
        ty += 0xFF;
      }
    }
    y = (ty >> 8) + partner->ofsY;
    effect_spawn_at(0x2E93, x, y, 0, (struct Actor *)partner);
  }
  if (((body_a->mode & 6) == 2) || ((body_a->mode & 6) == 4))
  {
    sprite_set_action((struct SpriteObj *)body_a, 6, 0x2034, 0);
    body_a->sprite->flags.bits.mode = 1;
  }
  body->state = hero_a_phase_place_or_next;
}

/*
 * Hero pair state after a jitter hit: once hero A's animation has finished, ends the attack
 * (hero_a_clear_partner_flag_anim) when hero A has repeated the hit as often as gPhaseTable allows
 * for this level; otherwise sends hero A back up beside its data's target spot (32 above the ground,
 * speed 0x400) with action 5, keeps the repeat count and goes on to hero_pair_timer_step_080c7104.
 */
void hero_a_phase_place_or_next(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct ActorPart *data;
    s32 limit;
    s32 fixedX;
    s32 fixedY;
    s32 fixedZ;
    s32 x;
    s32 y;
    s32 z;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        limit = gPhaseTable[world->flags2BF.byte >> 6];
        if (limit != 0 && limit <= (s32)(HERO_WORK(&hero_a->body)->timing & HERO_TIMER_COUNT_MASK))
        {
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = hero_a_clear_partner_flag_anim;
        }
        else
        {
            if (HERO_MODE_ACTIVE(body_a->mode))
            {
                data = body_a->part;
                fixedX = data->targetX;
                if (fixedX < 0)
                    fixedX += 0xFF;
                x = (fixedX >> 8) + 9;
                fixedY = data->targetY;
                if (fixedY < 0)
                    fixedY += 0xFF;
                y = (fixedY >> 8) + 0x10;
                fixedZ = data->targetH;
                if (fixedZ < 0)
                    fixedZ += 0xFF;
                z = fixedZ >> 8;
                place_targets((struct Actor *)body_a, x, y, z, -1);
                fixedZ = body_a->baseZ;
                if (fixedZ < 0)
                    fixedZ += 0xFF;
                body_a->arcHeight = (fixedZ >> 8) + 0x20;
                set_motion_offsets((struct Actor *)body_a, 0x400);
            }
            if (HERO_MODE_ACTIVE(body_a->mode))
            {
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x2034, 0);
                body_a->sprite->flags.bits.mode = 0;
            }
            HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & HERO_TIMER_COUNT_MASK;
            body->state = hero_pair_timer_step_080c7104;
        }
    }
}

/* Hero pair timer step, the B-side variant: the marks of hero A's step set the window for hero B's
   pose on the B key, then at the end of the step it stops the partner, starts hero B's next
   action and hands over to hero_pair_b_advance_place_finish. */
void hero_pair_timer_step_080c7104(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead20;
    s32 stepLo;
    s32 oldMode;
    void (*fn)(struct HeroBody *);

    hero_a = gWorld->slots[HERO_SLOT_A];
    heroA = &hero_a->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    step_motion((struct Actor *)heroA);
    oldMode = (HERO_WORK(heroA)->timing >> 12) & 0xF;
    rate = (s16)heroA->motionStart;
    lead20 = stepEnd - (((rate << 2) + rate) << 2);
    stepLo = heroA->dy * rate + stepEnd;
    stepEnd += heroA->dh * rate;
    stepStart = 0x4000;

    if (heroA->progress < stepEnd)
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;

    if (((HERO_WORK(heroA)->timing >> 12) & 0xF) != 0)
        goto after_zero;

    if (step_reached(heroA, lead20))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, stepLo, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroB, 2, 0x18, -0x18, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, heroB, 0, -0x28);
            obj_free_parts((struct SpriteObj *)heroB);
            world_mode_set_bit5();
            if (!world_mode_other_keys(2))
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepEnd))
    {
        world_mode_set_bit5();
        HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroB);
        goto after_zero;
    }

    if (heroA->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_other_keys(2))
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroB);
    body_set_pose(6, heroB, 0, -0x28);

after_zero:
    {
        s32 tmode = HERO_WORK(heroA)->timing >> 12;
        if (tmode != 0 && step_in_window(heroA, stepStart, stepEnd) && tmode > 1)
        {
            HERO_WORK(heroA)->timing &= 0xFFF;
            fn = hero_a_jitter_fx_b_step_start;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((HERO_WORK(heroA)->timing >> 12) == 1 && (HERO_WORK(heroA)->timing >> 12) != oldMode && heroA->progress < stepEnd && HERO_MODE_ACTIVE(heroB->mode))
    {
        sprite_set_action((struct SpriteObj *)heroB, 8, 0x2063, 0);
        heroB->sprite->flags.bits.mode = 1;
    }

    if ((heroA->flags & 0x20) != 0)
    {
        set_slot_value(0x59, -1);
        ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
        if (partner->part->hp == 0)
            obj_stop((struct Actor *)partner);
        effect_spawn_at(0x1E, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct Actor *)heroA);
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 7, 0x2034, 0);
            heroA->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(heroB->mode))
        {
            heroB->motionStart = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(0x4000, 0x2F);
            heroB->progress = 0;
            ((struct HeroFlagBits *)&heroB->flags)->active = 0;
        }
        body->state = hero_pair_b_advance_place_finish;
    }
}

/* Advances hero B's progress; once it is done, sends each active hero of the pair back to its
 * home spot, gives it its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_pair_b_advance_place_finish(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 home_x_fixed;
    s32 home_y_fixed;
    s32 home_h_fixed;
    s32 home_x;
    s32 home_y;
    s32 home_h;

    state_stack_advance_progress((struct Actor *)body_b);
          if ((body_b->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            /* home position, 24.8 fixed point to whole units (rounding toward zero) */
            data = body_a->part;
            home_x_fixed = data->targetX;
            if (home_x_fixed < 0)
                home_x_fixed += 0xFF;
            home_x = home_x_fixed >> 8;
            home_y_fixed = data->targetY;
            if (home_y_fixed < 0)
                home_y_fixed += 0xFF;
            home_y = home_y_fixed >> 8;
            home_h_fixed = data->targetH;
            if (home_h_fixed < 0)
                home_h_fixed += 0xFF;
            home_h = home_h_fixed >> 8;
            place_targets((struct Actor *)body_a, home_x, home_y, home_h, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_a)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = NULL;
            enter_finish_rebuild((struct Actor *)body_a);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            data = body_b->part;
            home_x_fixed = data->targetX;
            if (home_x_fixed < 0)
                home_x_fixed += 0xFF;
            home_x = home_x_fixed >> 8;
            home_y_fixed = data->targetY;
            if (home_y_fixed < 0)
                home_y_fixed += 0xFF;
            home_y = home_y_fixed >> 8;
            home_h_fixed = data->targetH;
            if (home_h_fixed < 0)
                home_h_fixed += 0xFF;
            home_h = home_h_fixed >> 8;
            place_targets((struct Actor *)body_b, home_x, home_y, home_h, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = NULL;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/*
 * State: hero A shakes: for frames 0-3 of its timer the offset comes from gJitterTable1 (x, y
 * pairs), after that it is random inside the box gJitterRange1 (x0, y0, x1, y1). Spawns effect
 * 0x2FE6 just left of A, gives B action 4 and starts a 4-step motion for B, then goes on to
 * hero_a_place_near_partner_if_b_active.
 */
void hero_a_jitter_fx_b_step_start(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 frame;
    s32 jitterX;
    s32 jitterY;

    /* timer bits 0-11: frames in this state */
    frame = HERO_WORK(body_a)->timing & 0xFFF;
    if (frame <= 3)
    {
        hero_a->body.dy = gJitterTable1[frame * 2];
        hero_a->body.dh = gJitterTable1[(HERO_WORK(body_a)->timing & 0xFFF) * 2 + 1];
    }
    else
    {
        s8 *box = gJitterRange1;

        if (box[0] < box[2])
            jitterX = box[0] + rand_below(box[2] - box[0], mt19937_next());
        else
            jitterX = box[2] + rand_below(box[0] - box[2], mt19937_next());
        hero_a->body.dy = jitterX;

        if (box[1] < box[3])
            jitterY = box[1] + rand_below(box[3] - box[1], mt19937_next());
        else
            jitterY = box[3] + rand_below(box[1] - box[3], mt19937_next());
        body_a->dh = jitterY;
    }
    effect_spawn_at(0x2FE6, body_a->posX / 0x100 - 4, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 4, 0x2063, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        /* progress runs to 0x4000 in 4 steps */
        body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 4);
        body_b->progress = 0;
        /* clears HERO_FLAG_PROGRESS_DONE */
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
    body->state = hero_a_place_near_partner_if_b_active;
}

/* Steps hero B's state stack and hero A's motion. Once hero B's flags bit 5 (active) is set: if hero A
 * is in mode 1 or 2 (mode bits 1-2), sends it to the partner's target point offset by the partner's
 * ofsX/ofsY/ofsZ plus (-10, +3, -21) pixels at speed 0x600, and plays action 4 of 0x2034 (looping)
 * when it still is; then keeps the low 12 bits of hero A's timer and goes on to
 * hero_a_jitter_step_alt_7d58. */
void hero_a_place_near_partner_if_b_active(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *a_body = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *b_body = &hero_b->body;
    struct HeroBody *partner = body->owner;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress((struct Actor *)b_body);
    step_motion((struct Actor *)a_body);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            x = partner->baseX / 256 + partner->ofsX - 10;
            y = partner->baseY / 256 + partner->ofsY + 3;
            z = partner->baseZ / 256 + partner->ofsZ - 21;
            place_targets((struct Actor *)a_body, x, y, z, -1);
            set_motion_start((struct Actor *)a_body, 0x600);
        }
        if ((a_body->mode & 6) == 2 || (a_body->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)a_body, 4, 0x2034, 0);
            a_body->sprite->flags.bits.mode = 0;
        }
        HERO_WORK(a_body)->timing = HERO_WORK(a_body)->timing & 0xFFF;
        body->state = hero_a_jitter_step_alt_7d58;
    }
}

/* Hero A jitter step (the alternate layout): the step window is widened by the jitter
   offsets; B key or A key inside it sets the pose and the timer, a reached step ends it,
   and the link to the partner (or the pair step) comes next. */
void hero_a_jitter_step_alt_7d58(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_full;
    s32 rate;
    s32 lead_step;
    s32 step_lo;
    void (*fn)(struct HeroBody *);

    hero_a = gWorld->slots[HERO_SLOT_A];
    a_body = &hero_a->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion((struct Actor *)a_body);
    rate = (s16)a_body->motionStart;
    lead_step = step_end - (((rate << 1) + rate) << 2);
    step_lo = a_body->dy * rate + step_end;
    step_end += a_body->dh * rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_step))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, step_lo, step_end))
    {
        set_body_part((struct SpriteObj *)a_body, 1, 0, 0x14, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, a_body, 0x14, -0x14);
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
            HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (a_body->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a_body);
    body_set_pose(6, a_body, 0x14, -0x14);

after_zero:
    {
        /* a timer mode above 1 inside the window links to the partner */
        s32 timer_mode = HERO_WORK(a_body)->timing >> 12;
        if (timer_mode != 0 && step_in_window(a_body, step_full, step_end) && timer_mode > 1)
        {
            HERO_WORK(a_body)->timing &= 0xFFF;
            fn = hero_a_jitter_link_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((a_body->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action((struct SpriteObj *)a_body, 5, 0x2034, 0);
            a_body->sprite->flags.bits.mode = 0;
        }
        HERO_WORK(a_body)->timing &= 0xFFF;
        body->state = hero_a_pair_step_83f8;
    }
}

/* Hero A pair step: the step window is widened by the jitter offsets; the B key or A key
   inside it sets the pose and the timer, a reached step ends it, and a timer mode above 1
   links to the partner. Otherwise the A hero's contact is resolved and the partner flag
   is cleared, with a spark effect when the partner has the matching flags. */
void hero_a_pair_step_83f8(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_full;
    s32 rate;
    s32 lead_step;
    s32 step_lo;
    s32 fx_x;
    s32 fx_y;
    void (*fn)(struct HeroBody *);

    hero_a = gWorld->slots[HERO_SLOT_A];
    a_body = &hero_a->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion((struct Actor *)a_body);
    rate = (s16)a_body->motionStart;
    lead_step = step_end - (((rate << 1) + rate) << 2);
    step_lo = a_body->dy * rate + step_end;
    step_end += a_body->dh * rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_step))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, step_lo, step_end))
    {
        set_body_part((struct SpriteObj *)a_body, 1, 0, 0x14, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, a_body, 0x14, -0x14);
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
            HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (a_body->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a_body);
    body_set_pose(6, a_body, 0x14, -0x14);

after_zero:
    {
        /* a timer mode above 1 inside the window links to the partner */
        s32 timer_mode = HERO_WORK(a_body)->timing >> 12;
        if (timer_mode != 0 && step_in_window(a_body, step_full, step_end) && timer_mode > 1)
        {
            HERO_WORK(a_body)->timing &= 0xFFF;
            fn = hero_a_jitter_link_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((a_body->flags & 0x20) != 0)
    {
        ((struct HeroCcBits *)&a_body->cc)->low = 0;
        a_body->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)a_body, (struct PartnerObj *)partner, 0, 0, 0x0403048B);
        a_body->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            fx_x = partner->baseX / 0x100 + partner->ofsX + 4;
            fx_y = partner->baseY / 0x100 + partner->ofsY;
            effect_spawn_at(0x70B, fx_x, fx_y, 0x18, (struct Actor *)partner);
        }
        body->state = hero_a_clear_partner_flag_anim;
    }
}

struct PoseRecord
{
    u8 filler0[0x46];
    u8 byte46;
    u8 filler47;
    struct PoseFlagBits word48;
};
extern u8 *gParty;


/* Once hero A's animation has finished: gives A (if active) action 5 of sprite 0x2034, then sends it
   to a spot just off its home position (9 px right, 0x10 px down) with its height 0x20 px above its
   target, at speed 0x400, and hands over to hero_a_active_step_fx_anim_alt. */
void hero_a_sprite_active_place_target_alt(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct ActorPart *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            /* home position, 24.8 fixed point to whole units */
            data = body_a->part;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = (fixedX >> 8) + 9;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = (fixedY >> 8) + 0x10;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = fixedH >> 8;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            fixedH = body_a->baseZ;
            if (fixedH < 0)
                fixedH += 0xFF;
            body_a->arcHeight = (fixedH >> 8) + 0x20;
            set_motion_offsets((struct Actor *)body_a, 0x400);
        }
        body->state = hero_a_active_step_fx_anim_alt;
    }
}

/* Moves hero A until its motion is done (flags bit 5), then plays sound slot 0x2E, spawns effect 0x1E
   at A's position, gives A (if active) action 7 of sprite 0x2034 in play mode 1 and hands over to
   jitter_place_a_hero_pair_place_both_finish_alt. */
void hero_a_active_step_fx_anim_alt(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    s32 fixedX;
    s32 fixedY;
    s32 fixedZ;
    s32 x;
    s32 y;
    s32 z;

    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        /* position, 24.8 fixed point to whole units */
        fixedX = body_a->posX;
        if (fixedX < 0)
            fixedX += 0xFF;
        x = fixedX >> 8;
        fixedY = body_a->posY;
        if (fixedY < 0)
            fixedY += 0xFF;
        y = fixedY >> 8;
        fixedZ = body_a->posZ;
        if (fixedZ < 0)
            fixedZ += 0xFF;
        z = fixedZ >> 8;
        effect_spawn_at(0x1E, x, y, z, (struct Actor *)body_a);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 7, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = jitter_place_a_hero_pair_place_both_finish_alt;
    }
}

/*
 * Hero pair state: waits for hero A's current animation to end, then for hero A and then hero B
 * (each only in mode 2 or 4) sends the hero to its data's target position (8.8 fixed point,
 * speed 0x400), sets the standing action (0x2002, or 0x204F when it has a pose), faces it along
 * its span, clears its sprite mode, clears its state and hands it to enter_finish_rebuild.
 */
void jitter_place_a_hero_pair_place_both_finish_alt(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        /* hero A */
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            data = body_a->part;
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
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_a)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_a->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }

        /* hero B */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            data = body_b->part;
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
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body_b)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body_b->sprite->flags.bits.mode = 0;
        }
                  if (HERO_MODE_ACTIVE(body_b->mode))
          {
              body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }
    }
}

/* Clears the partner's bit 1 in its data's flags111 and stops the partner when its unkF6 is 0. Then, if hero A is
 * active, starts action 6 of sprite 0x2034 in play mode 1, and hands the body over to
 * hero_a_sprite_active_place_target_alt. */
void hero_a_clear_partner_flag_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->owner;

    ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
    if (partner->part->hp == 0)
        obj_stop((struct Actor *)partner);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 6, 0x2034, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    body->state = hero_a_sprite_active_place_target_alt;
}

/* Once hero B's sprite has flag 8 set: if hero B's mode bits 1-2 are 1 or 2 (it is on the field), starts
   animation 3 (0x2063) on hero B and sets its sprite mode to 1. Then hands this body over to
   hero_b_visible_anim_b_rate_a_alt. hero_pair_pose_a_anim is the same step for hero A. */
void hero_b_sprite_active_anim3_to_3bec(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero->body;

    if ((body_b->sprite->flags.byte & 8) != 0)
    {
                  if (HERO_MODE_ACTIVE(body_b->mode))
          {
              sprite_set_action((struct SpriteObj *)body_b, 3, 0x2063, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_b_visible_anim_b_rate_a_alt;
    }
}

void hero_a_step_sprite_anim5_to_3754(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero->body;

    step_motion((struct Actor *)body_a);
    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = hero_a_active_link_place_finish;
    }
}

/* Once player B's sprite has finished its animation, and B is active on the field, plays
 * action 3 (sprite 0x2063) and sets the sprite's mode to 1; then moves on to
 * hero_b_visible_anim_b_rate_a. */
void hero_b_sprite_active_anim3_to_2f20(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 3, 0x2063, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_b_visible_anim_b_rate_a;
    }
}

void hero_a_sprite_active_anim8_to_2520(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    /* Hero A's animation has finished. If A is still on the field, it starts
       action 8 of sprite 0x2034 and clears its sprite mode bits. Then this
       state hands over to hero_pair_place_and_finish. */
    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2034, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = hero_pair_place_and_finish;
    }
}

/* Steps hero B's body motion. Once its flag 0x20 is set (the motion is done), the state moves on to
   hero_b_set_rate_if_idle. */
void hero_b_step_active_to_176c(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];

    step_motion((struct Actor *)(&hero_b->body));
    if ((hero_b->body.flags & 0x20) != 0)
        body->state = hero_b_set_rate_if_idle;
}

/* Starts the hero pair's pose: takes the pose value from this body's party record, gives both heroes
   and the partner the same anim, resets their unk50, frame (0x100) and count, then goes on to
   hero_pair_pose_setup_place_finish and schedules the partner's pose task. Returns 1. */
u32 hero_pair_start_store_pose(struct HeroBody *body)
{
    struct ActorPart *data;
    u8 *partyRec;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    void *anim;

    partyRec = gParty - ((((body->part->slot << 4) - body->part->slot) << 2) + 0x3C);
    data = body->part;
    data->damageScale = *(u16 *)(partyRec + 0x2A);
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    body_b->owner = partner;
    body_a->owner = partner;
    anim = body->anim;
    body_b->anim = anim;
    body_a->anim = anim;
    partner->unk50 = 0;
    body_b->unk50 = 0;
    body_a->unk50 = 0;
    partner->motionSpeed = 0x100;
    body_b->motionSpeed = 0x100;
    body_a->motionSpeed = 0x100;
    body->state = hero_pair_pose_setup_place_finish;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

/*
 * Ends a pair sequence: sets world byte0E to 6 and the top two bits of the world's modeByte from
 * two party flags (byte46 bit 3 -> bit 6, word48 bit 5 -> bit 7), draws B 0x10 layers below A,
 * walks A to 8/16 pixels right/down of its data target and B to 10/16 pixels left/up of its own,
 * plays their arrive poses (A: 0x2034, B: 0x2063), lets A finish through enter_finish_flag and
 * hands over to hero_b_wait_idle. ((mode & 6) == 2 or 4: a body that is shown.)
 */
void hero_pair_pose_setup_place_finish(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct ActorPart *data;
    struct PoseRecord *party;
    struct World *world;
    s32 lowFlag;
    s32 highFlag;
    s32 mode_bits;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    gWorld->unk0E = 6;
    world = gWorld;
    party = (struct PoseRecord *)gParty;
    lowFlag = (party->byte46 >> 3) & 1;
    highFlag = party->word48.field5;
    highFlag &= 1;
    mode_bits = (lowFlag + (highFlag << 1)) << 6;
    world->mode.byte = (world->mode.byte & 0x3F) | mode_bits;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    body_b->drawDepth = body_a->drawDepth - 0x10;
    set_slot_value(0x53, -1);

    /* A walks to its data target, 8 pixels right and 16 down */
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        data = body_a->part;
        tx = data->targetX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + 8;
        ty = data->targetY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + 0x10;
        tz = data->targetH;
        if (tz < 0)
            tz += 0xFF;
        z = tz >> 8;
        place_targets((struct Actor *)body_a, x, y, z, -1);
        set_motion_start((struct Actor *)body_a, 0x200);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 0, 0x2034, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = 0;
        enter_finish_flag((struct Actor *)body_a);
    }

    /* B walks to its data target, 10 pixels left and 16 up */
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        data = body_b->part;
        tx = data->targetX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) - 10;
        ty = data->targetY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) - 0x10;
        tz = data->targetH;
        if (tz < 0)
            tz += 0xFF;
        z = tz >> 8;
        place_targets((struct Actor *)body_b, x, y, z, -1);
        set_motion_start((struct Actor *)body_b, 0x200);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 0, 0x2063, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body->state = hero_b_wait_idle;
}
