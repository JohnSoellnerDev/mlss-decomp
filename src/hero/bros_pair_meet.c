/* Hero pair meeting: the pair pose start, each hero's go-to-partner and step states, and the
 * pair's meet and release. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite_entry.h"
#include "struct/actor_part.h"
#include "struct/sprite_mirror_byte.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/hero_span.h"
#include "struct/hero_flag_bits.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_pair_meet.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "system/ram_routines.h"
#include "script/slot_values.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"

extern struct World *gWorld;

extern u8 *gParty;

/* Starts a hero pair: the body's pose value is taken from its party entry, both hero bodies (A and B)
 * get the same partner and animation, their slot50 and speed are reset, and the state moves on to
 * hero_a_go_to_partner. Schedules the partner's pose task. */
u32 hero_pair_start(struct Actor *body)
{
    u8 **party = &gParty;
    struct ActorPart *data = body->part;
    struct Actor *partner;
    struct Actor *hero_a_body;
    struct Actor *hero_b_body;
    u32 anim;
    u8 *entry;

    entry = *party - (data->slot * 0x3C + 0x3C);
    data->damageScale = *(u16 *)(entry + 0x2A);
    hero_a_body = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    hero_b_body->owner = partner;
    hero_a_body->owner = partner;
    anim = (u32)body->anim;
    hero_b_body->anim = (const u8 *)anim;
    hero_a_body->anim = (const u8 *)anim;
    partner->savedState = 0;
    hero_b_body->savedState = 0;
    hero_a_body->savedState = 0;
    partner->motionSpeed = 0x100;
    hero_b_body->motionSpeed = 0x100;
    hero_a_body->motionSpeed = 0x100;
    body->state = (void (*))(u32)hero_a_go_to_partner;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task(partner);
    return 1;
}
// Pair-pose state: sets the pose's speed and sprite frame (data flag 0x400: slow, 0x800: fast),
// plays sound 0x3F, and when hero A is in mode 2 or 4 sends it to 0x20 px left of the partner's
// target (plus the partner's x/y offsets, speed 0x300) and starts its run animation, facing along
// its span. Next state: hero_a_begin_step.
void hero_a_go_to_partner(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct Actor *partner;
    s32 t;
    s32 x;
    s32 y;
    s16 *span;

    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    partner = body->owner;
    if (body->part->unk11E & 0x400)
    {
        body->motionSpeed = 0xCC;
        ((struct SpriteEntry *)body->sprite)->frame = 0xC;
    }
    if (body->part->unk11E & 0x800)
    {
        body->motionSpeed = 0x199;
        ((struct SpriteEntry *)body->sprite)->frame = 0x19;
    }
    set_slot_value(0x3F, -1);
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        /* 24.8 target to whole pixels */
        t = partner->baseX;
        if (t < 0)
            t += 0xff;
        x = (t >> 8) + partner->ofsX - 0x20;
        y = partner->baseY;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        y += partner->ofsY;
        place_targets(heroBody, x, y, 0, -1);
        set_motion_start(heroBody, 0x300);
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        if (heroBody->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0x204F, 0);
        }
        /* mirrored when span.a >= span.b */
        ((struct SpriteMirrorByte *)&((struct SpriteEntry *)heroBody->sprite)->unk11)->mirror = (span = &HERO_WORK(heroBody)->span.a)[0] >= span[1];
        ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 0;
    }
    body->state = (void (*))(u32)hero_a_begin_step;
}

extern struct Sys gSys;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* Actor.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20



/* Step of hero A's begin state: advances its body. Once the body's flag 0x20 is set, a walking
 * or jumping mode (2 or 4) starts a progress over 8 frames (0x4000 / 8 per frame), the hero's
 * active bit is cleared, and the body moves on to hero_a_show_anim_0. */
void hero_a_begin_step(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];

    step_motion((&hero->body));
    if ((hero->body.flags & 0x20) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_show_anim_0;
    }
}

void hero_a_begin_step_sprite(struct Actor *body)
{
    /* Once the sprite's animation is over (flag 8), starts the slow step. If the hero
       is active on the field, first sets its rate to 0x4000 / 4, resets its progress,
       and clears the active flag. */
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];

    if ((hero->body.sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 4);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_begin_slow_step;
    }
}

/* State of hero A's sequence: advances the progress of hero A's body; once it is done, sets
 * flag 0x40000000 on both heroes, plays sound 0x7C and, while the body is active, starts sprite
 * action 0x2024 and a new progress over 20 frames (0x4000 / 20 per frame). Clears the top 4 bits
 * of its timer and moves on to hero_a_step_with_input. */
void hero_a_begin_slow_step(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    state_stack_advance_progress(body_a);
    if ((hero->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_cur_flags_both(0x40000000);
        set_slot_value(0x7C, -1); /* plays sound 0x7C */
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 1, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_step_with_input;
    }
}

// Hero A's step while the player walks it along its route. Each frame the progress is advanced
// and the timer's top nibble is set to a pending action: a press of the button inside the step
// window starts a turn, reaching the end of the step sets the step-done bit, and holding the
// button down starts the next step. A pending action other than the first one switches the
// body to hero_a_step_once; otherwise the sprite is set up and the body hands over to the partner.
void hero_a_step_with_input(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *hero_body;
    s32 step_end;
    s32 step_start;
    s32 timer_mode;
    void (*fn)(struct Actor *);

    hero = gWorld->slots[HERO_SLOT_A];
    hero_body = &hero->body;
    step_end = 0x4000;
    step_start = 0;
    state_stack_advance_progress(hero_body);
    if (hero->body.progress < step_end)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((HERO_WORK(&hero->body)->timing >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, step_start, step_end) && (gSys.keys[1].pressed & 1))
        HERO_WORK(hero_body)->timing = (HERO_WORK(hero_body)->timing & 0xFFF) | 0x2000;
    if ((HERO_WORK(hero_body)->timing >> 12) != 0)
        goto after_zero;
    if (step_reached(hero_body, step_end))
    {
        world_mode_set_bit4();
        HERO_WORK(hero_body)->timing = (HERO_WORK(hero_body)->timing & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (hero_body->progress > step_end)
        goto after_zero;
    if (!((gSys.keys[1].pressed & 1) || (gSys.keys[1].pressed & 3)))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    HERO_WORK(hero_body)->timing = (HERO_WORK(hero_body)->timing & 0xFFF) | 0x1000;
after_zero:
    timer_mode = HERO_WORK(hero_body)->timing >> 12;
    if (timer_mode != 0 && step_in_window(hero_body, step_start, step_end) && timer_mode > 1)
    {
        HERO_WORK(hero_body)->timing &= 0xFFF;
        fn = hero_a_step_once;
        body->state = (void (*)(struct Actor *))fn;
        fn(body);
        return;
    }
    if ((hero_body->flags & 0x20) == 0)
        return;
    if ((hero_body->mode & 6) == 2 || (hero_body->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)hero_body, 3, 0x2024, 0);
        hero_body->sprite->flags.bits.mode = 1;
    }
    if ((hero_body->mode & 6) == 2 || (hero_body->mode & 6) == 4)
    {
        hero_body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        hero_body->progress = 0;
        ((struct HeroFlagBits *)&hero_body->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_a_link_to_partner;
}

/* HeroSprite.flags: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8




/* Advances hero A's state-stack progress. Once hero A's body has flag 0x20 set (its link to this body is
 * made), clears slot 0x7E, resets its cc low bits and scale (0x100 = 1.0), resolves the contact action
 * 0x08052002 with the partner, counts it, and moves this body on to hero_a_begin_step_sprite_15. */
void hero_a_link_to_partner(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(body_a);
    if ((hero->body.flags & 0x20) != 0)
    {
        set_slot_value(0x7E, -1);
        ((struct HeroCcBits *)&hero->body.cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x08052002);
        body_a->count = body_a->count + 1;
        body->state = (void (*)(struct Actor *))hero_a_begin_step_sprite_15;
    }
}

/* Once hero A's sprite reports done (flag 8), a hero in a mode-2 or mode-4 step gets a 15-frame
 * step rate with progress reset and its active flag cleared; then the body moves to
 * hero_a_prepare_step. */
void hero_a_begin_step_sprite_15(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];

    if ((hero->body.sprite->flags.byte & 8) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xF);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_prepare_step;
    }
}

/*
 * Hero pair state: steps hero A's progress and, once it has finished, puts an active hero A back to
 * its default action (unmirrored, sprite mode 0), restarts its progress to run out in 2 frames
 * (rate 0x4000 / 2) and goes on with hero_pair_place_finish.
 */
void hero_a_prepare_step(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    state_stack_advance_progress(body_a);
    if ((hero->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_pair_place_finish;
    }
}

/*
 * Hero pair state: steps hero A's motion and, once it has finished (flag 0x20), for hero A and
 * then hero B (each only in mode 2 or 4), sends the hero to its data's target position (8.8 fixed
 * point, speed 0x400), sets the standing action (0x2002, or 0x204F when it has a pose), faces it
 * along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_finish(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        /* hero A */
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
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
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x400);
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
            enter_finish_rebuild(body_a);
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
            place_targets(body_b, x, y, h, -1);
            set_motion_start(body_b, 0x400);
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
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }
    }
}

/*
 * Hero pair state: an active hero A starts action 2 (0x2024, sprite mode 1) and restarts its
 * progress to run out in a single frame (rate 0x4000 / 1); then hero_a_link_to_partner_b waits
 * for it.
 */
void hero_a_step_once(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    if (HERO_MODE_ACTIVE(hero->body.mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2024, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 1);
        body_a->progress = 0;
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_a_link_to_partner_b;
}

/* Link state for hero A: advances hero A's progress; once it has its link flag (0x20) set, drops
 * the slot-0x7D value, clears the cc bits, resets its scale to 1.0 and plays the link action
 * against the partner, then hands the partner's body on to hero_a_step_sprite_18. */
void hero_a_link_to_partner_b(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(body_a);
    if ((hero->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x7D, -1);
        ((struct HeroCcBits *)&hero->body.cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x08052102);
        body_a->count = body_a->count + 1;
        body->state = (void (*)(struct Actor *))hero_a_step_sprite_18;
    }
}

/*
 * Hero pair state: once hero A's animation has finished, an active hero A plays action 4
 * (0x2024) with sprite mode 0 and restarts its progress to run out in 18 frames
 * (rate 0x4000 / 0x12), then goes on with hero_a_show_anim_5.
 */
void hero_a_step_sprite_18(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 4, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x12);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_show_anim_5;
    }
}

/* Waits for hero A's current animation to finish, then puts it in its default pose (action 0,
 * unmirrored), lets its progress run for 2 frames and moves on to
 * pair_meet_hero_pair_place_finish_b. */
void hero_a_sprite_step_2(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            /* progress counts up to 0x4000 at rate per frame */
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))pair_meet_hero_pair_place_finish_b;
    }
}

/* Advances hero A's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void pair_meet_hero_pair_place_finish_b(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 home_x_fixed;
    s32 home_y_fixed;
    s32 home_h_fixed;
    s32 home_x;
    s32 home_y;
    s32 home_h;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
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
            place_targets(body_a, home_x, home_y, home_h, -1);
            set_motion_start(body_a, 0x400);
        }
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
            body_a->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_a);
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
            place_targets(body_b, home_x, home_y, home_h, -1);
            set_motion_start(body_b, 0x400);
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
            body_b->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_b);
        }
    }
}


/* Advances hero A's progress. Once it is done (flag 0x20) and hero A is in an active mode, hero A
 * plays action 5 with animation 0x2024 and sprite mode 1. Then this body moves on to hero_a_sprite_step_2. */
void hero_a_show_anim_5(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    state_stack_advance_progress(body_a);
    if ((hero->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_sprite_step_2;
    }
}

/* Advances hero A's progress. Once that is done (flag 0x20), an active hero A (mode 2 or 4) shows
 * animation 0x2024 held on its last frame, and this body moves on to hero_a_begin_step_sprite. */
void hero_a_show_anim_0(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero->body;

    state_stack_advance_progress(body_a);
    if ((hero->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_begin_step_sprite;
    }
}

/* Starts the hero pair's pose: takes the pose value from this body's party record, gives both heroes
   and the partner the same anim, resets their unk50, frame (0x100) and count, then goes on to
   hero_b_go_to_partner and schedules the partner's pose task. Returns 1. */
u32 pair_meet_hero_pair_start_b(struct Actor *body)
{
    struct ActorPart *data;
    u8 *party_rec;
    struct Actor *body_a;
    struct Actor *body_b;
    struct Actor *partner;
    const u8 *anim;

    party_rec = gParty - ((((body->part->slot << 4) - body->part->slot) << 2) + 0x3C);
    data = body->part;
    data->damageScale = *(u16 *)(party_rec + 0x2A);
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    body_b->owner = partner;
    body_a->owner = partner;
    anim = body->anim;
    body_b->anim = anim;
    body_a->anim = anim;
    partner->savedState = 0;
    body_b->savedState = 0;
    body_a->savedState = 0;
    partner->motionSpeed = 0x100;
    body_b->motionSpeed = 0x100;
    body_a->motionSpeed = 0x100;
    body->state = (void (*)(struct Actor *))hero_b_go_to_partner;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/* Pair-pose state: sets the pose's speed (body->frame) and sprite frame (data flag 0x400: slow,
 * 0x800: fast), plays sound 0x3F, and when hero B is in mode 2 or 4 sends it to 0x28 px left of
 * the partner's target (plus the partner's x/y offsets, speed 0x300) and starts its run animation,
 * facing along the span. Next state: hero_b_begin_step. */
void hero_b_go_to_partner(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;
    struct Sprite *sprite;
    struct HeroSpan *span;

    if ((body->part->unk11E & 0x400) != 0)
    {
        body->motionSpeed = 0xCC;
        body->sprite->animSpeed = 0xC;
    }
    if ((body->part->unk11E & 0x800) != 0)
    {
        body->motionSpeed = 0x199;
        body->sprite->animSpeed = 0x19;
    }
    set_slot_value(0x3F, -1);
    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
    {
        /* 24.8 target to whole pixels */
        tx = partner->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + partner->ofsX - 0x28;
        ty = partner->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + partner->ofsY;
        place_targets(body_b, x, y, 0, -1);
        set_motion_start(body_b, 0x300);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        sprite = body_b->sprite;
        {
            /* mirrored when span.a >= span.b */
            s32 flip = 0;
            span = &HERO_WORK(body_b)->span;
            if (span->a >= span->b)
                flip = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
        }
        body_b->sprite->flags.bits.mode = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_begin_step;
}

/* Steps hero B's motion. Once its flag 0x20 is set, a hero in mode 2 or 4 gets its walk rate (0x4000 / 11)
 * and progress reset and the flag cleared; then it waits in hero_b_show_anim_0. */
void hero_b_begin_step(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];

    step_motion((&hero->body));
    if ((hero->body.flags & 0x20) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xB);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_show_anim_0;
    }
}

/* Once hero B's sprite animation is over (flag 8), starts the slow step. If the hero is active on
 * the field, first sets its rate to 0x4000 / 4, resets its progress, and clears the active flag. */
void hero_b_begin_step_sprite(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];

    if ((hero->body.sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 4);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_begin_slow_step;
    }
}

/* Advances hero B's progress; once it's done, calls set_cur_flags_both(0x40000000), plays sound 0x7C,
 * puts B in action 1 (0x2053), starts a slow step (rate 0x4000 / 20), keeps the low 12 bits of B's
 * timer and goes on in hero_b_step_with_input. */
void hero_b_begin_slow_step(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_cur_flags_both(0x40000000);
        set_slot_value(0x7C, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 1, 0x2053, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_with_input;
    }
}


/* Hero B's step while it waits for the player: its progress advances, and inside the step window
   the keys set the top nibble of the body's timer (a pending command, low 12 bits kept). A pending
   command with a high enough value steps the hero (hero_b_step_once); otherwise, once the step
   ends, the hero links to its partner (hero_b_link_to_partner). */
void hero_b_step_with_input(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    s32 stepEnd;
    s32 stepStart;
    void (*fn)(struct Actor *);

    hero = gWorld->slots[HERO_SLOT_B];
    heroBody = &hero->body;
    stepEnd = 0x4000;
    stepStart = 0;
    state_stack_advance_progress(heroBody);
    if (hero->body.progress < stepEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((HERO_WORK(&hero->body)->timing >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, stepStart, stepEnd) && (gSys.keys[1].pressed & 2))
        HERO_WORK(heroBody)->timing = (HERO_WORK(heroBody)->timing & 0xFFF) | 0x2000;
    if ((HERO_WORK(heroBody)->timing >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, stepEnd))
    {
        world_mode_set_bit5();
        HERO_WORK(heroBody)->timing = (HERO_WORK(heroBody)->timing & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > stepEnd)
        goto after_zero;
    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;
    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;
    HERO_WORK(heroBody)->timing = (HERO_WORK(heroBody)->timing & 0xFFF) | 0x1000;
after_zero:
    {
        s32 tmode = HERO_WORK(heroBody)->timing >> 12;
        if (tmode != 0 && step_in_window(heroBody, stepStart, stepEnd) && tmode > 1)
        {
            HERO_WORK(heroBody)->timing &= 0xFFF;
            fn = hero_b_step_once;
            body->state = (void (*)(struct Actor *))fn;
            fn(body);
            return;
        }
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroBody, 3, 0x2053, 0);
        heroBody->sprite->flags.bits.mode = 1;
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        heroBody->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        heroBody->progress = 0;
        ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_link_to_partner;
}


/*
 * State step for hero B: advances hero B's progress, and once its flag 0x20 is set, clears slot 0x7E,
 * clears its cc bits and puts its scale back to 0x100 (1.0), runs the contact action (code
 * 0x08052003) against the partner, counts it, and moves on to hero_b_begin_step_sprite_15.
 */
void hero_b_link_to_partner(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroBody = &hero->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(heroBody);
    if ((hero->body.flags & 0x20) != 0)
    {
        set_slot_value(0x7E, -1);
        ((struct HeroCcBits *)&hero->body.cc)->low = 0;
        heroBody->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)heroBody, (struct PartnerObj *)partner, 0, 0, 0x08052003);
        heroBody->count = heroBody->count + 1;
        body->state = (void (*)(struct Actor *))hero_b_begin_step_sprite_15;
    }
}

/* Hero B's sprite has flag 8 set: if he is in mode 2 or 4, his step starts at rate 0x4000 / 15 from progress 0,
   and his active bit is cleared. Either way the state moves on to hero_b_prepare_step. */
void hero_b_begin_step_sprite_15(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];

    if ((hero->body.sprite->flags.byte & 8) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xF);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_prepare_step;
    }
}

/* Advances hero B's state-stack progress. When its motion ends, hero B (if it is in mode 2 or 4)
   takes action 0 unflipped, starts a new progress over 2 frames (rate 0x4000 / 2), and the state
   goes on with hero_pair_place_a_then_b. */
void hero_b_prepare_step(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero->body;

    state_stack_advance_progress(body_b);
    if ((hero->body.flags & 0x20) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 2);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_pair_place_a_then_b;
    }
}

/* Advances hero B's state-stack progress. When its motion ends, each hero in turn (A, then B)
   walks back to its home spot (its data's target, in 1/256 pixels), takes its idle action facing
   along its span, and clears its state to enter the finish rebuild. */
void hero_pair_place_a_then_b(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 x;
    s32 y;
    s32 h;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            data = body_a->part;
            x = data->targetX / 0x100;
            y = data->targetY / 0x100;
            h = data->targetH / 0x100;
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x400);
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
            body_a->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_a);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            data = body_b->part;
            x = data->targetX / 0x100;
            y = data->targetY / 0x100;
            h = data->targetH / 0x100;
            place_targets(body_b, x, y, h, -1);
            set_motion_start(body_b, 0x400);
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
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = (void (*)(struct Actor *))NULL;
            enter_finish_rebuild(body_b);
        }
    }
}


/* Hero B (if it is in mode 2 or 4) takes action 2 (0x2053) with sprite mode 1 and starts a new
   progress over a single frame (rate 0x4000 / 1); the state goes on with hero_b_link_to_partner_b. */
void hero_b_step_once(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero->body;

    if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2053, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 1);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_link_to_partner_b;
}

/* Waits for the hero B body's motion to finish, then clears its link flag, resets its scale,
   runs the partner's release action and moves the body on to hero_b_sprite_step_20. */
void hero_b_link_to_partner_b(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroBody = &hero->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(heroBody);
    if ((hero->body.flags & 0x20) != 0)
    {
        set_slot_value(0x7D, -1);
        ((struct HeroCcBits *)&hero->body.cc)->low = 0;
        heroBody->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)heroBody, (struct PartnerObj *)partner, 0, 0, 0x08052103);
        heroBody->count = heroBody->count + 1;
        body->state = (void (*)(struct Actor *))hero_b_sprite_step_20;
    }
}

/* Waits for hero B's sprite to finish its animation. Then hero B (if it is in mode 2 or 4) takes
 * action 4 (0x2053) without the sprite mode, starts a new progress over 20 frames (rate 0x4000 / 20),
 * and the state goes on with hero_b_show_anim_5. */
void hero_b_sprite_step_20(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero->body;

    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 4, 0x2053, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_show_anim_5;
    }
}

/* Actor.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)

/* Hero B state (after hero_b_show_anim_5): once its animation has finished (sprite flags bit 3),
 * switches it back to action 0, unmirrored, in sprite mode 0, starts a 2-frame progress step
 * and hands over to hero_pair_place_b_then_a. */
void hero_b_sprite_step_2(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroBody = &hero->body;

    if ((heroBody->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&heroBody->sprite->mirror)->flip = 0;
            heroBody->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(heroBody->mode))
        {
            heroBody->motionStart = HERO_RATE_FRAMES(2);
            heroBody->progress = 0;
            ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_pair_place_b_then_a;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished (flag 0x20), for hero B and
 * then hero A (each only in mode 2 or 4), sends the hero to its data's target position (8.8 fixed
 * point, speed 0x400), sets the standing action (0x2002, or 0x204F when it has a pose), faces it
 * along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_b_then_a(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *bodyA = &world->slots[HERO_SLOT_A]->body;
    struct ActorPart *heroB = world->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;
    struct ActorPart *data;
    u8 *mode;
    struct Sprite *sprite;
    s16 *span;
    s32 mirror;
    s32 x;
    s32 y;
    s32 h;
    s32 fixed;

    state_stack_advance_progress(bodyB);
    if ((bodyB->flags & 0x20) != 0)
    {
        /* hero B */
        if ((heroB->body.mode & 6) == 2 || (heroB->body.mode & 6) == 4)
        {
            data = bodyB->part;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets(bodyB, x, y, h, -1);
            set_motion_start(bodyB, 0x400);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->part->slot == -1)
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            sprite = bodyB->sprite;
            mirror = 0;
            span = &HERO_WORK(bodyB)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            bodyB->sprite->flags.bits.mode = 0;
        }
        mode = &bodyB->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }

        /* hero A */
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->part;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets(bodyA, x, y, h, -1);
            set_motion_start(bodyA, 0x400);
        }
        mode = &bodyA->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            if (bodyA->part->slot == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            sprite = bodyA->sprite;
            mirror = 0;
            span = &HERO_WORK(bodyA)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            bodyA->sprite->flags.bits.mode = 0;
        }
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
}

/* Advances hero B's motion. Once it is active (flags bit 5), a hero in mode 2 or 4 switches to
   the show animation (action 5, art 0x2053) with its sprite in mode 1, then the body moves on to
   hero_b_sprite_step_2. */
void hero_b_show_anim_5(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroBody = &hero->body;

    state_stack_advance_progress(heroBody);
    if ((heroBody->flags & 0x20) != 0)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 5, 0x2053, 0);
            heroBody->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_sprite_step_2;
    }
}

/* Advances hero B's state stack. Once its motion has finished (flag 0x20), if its mode is 2 or 4 (held or
 * stopped) it shows animation 0x2053 from action 0 and sets the sprite mode to 1, then moves on to
 * hero_b_begin_step_sprite. */
void hero_b_show_anim_0(struct Actor *body)
{
    struct ActorPart *hero = gWorld->slots[HERO_SLOT_B];
    struct Actor *heroBody = &hero->body;

    state_stack_advance_progress(heroBody);
    if ((heroBody->flags & 0x20) != 0)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0x2053, 0);
            heroBody->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_begin_step_sprite;
    }
}
