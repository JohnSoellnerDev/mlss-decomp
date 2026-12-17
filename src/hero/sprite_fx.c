/* Sprite effects of the partner jumps and link hits, then the hand-over of the partner to hero
 * B and its end states. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/hero_data_flag_bits.h"
#include "ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/sprite_fx.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/world_mode.h"
#include "hero/body_steps.h"
#include "structs.h"
#include "hero/body_speed.h"
#include "hero/hero_inline.h"
#include "hero/pair_anim_start.h"
#include "hero/jitter_place.h"

extern struct Sys gSys;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit set when the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* Actor.flags bit set once the body's current motion has finished. */
#define HERO_FLAG_MOTION_DONE 0x20

extern struct World *gWorld;

/*
 * Once hero A's animation has finished: plays sound 0x2B, puts hero B in action 2 (0x2062), and
 * sends hero A on a jump (peak height 0x28, speed 0x399) to 24 px left of its partner's target
 * point, in action 6 (0x2024). Then hands over to hero_a_partner_action_b054.
 */
void hero_a_sprite_place_partner(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    /* sprite flags bit 3: the animation has finished */
    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 2, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            u16 peak;

            place_targets(body_a, partner->baseX / 0x100 + partner->ofsX - 0x18, partner->baseY / 0x100 + partner->ofsY, 0, -1);
            peak = 0x28;
            body_a->arcHeight = peak;
            set_motion_offsets(body_a, 0x399);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 6, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(body_a)->timing &= 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_partner_action_b054;
    }
}


static inline void pair_mode_set(u32 bits)
{
    gWorld->mode.bits.f45 |= bits;
}

static inline u32 pair_mode_other(u32 bits)
{
    return (gWorld->mode.bits.m2 & ~bits) != 0;
}

/* Soft frame values (0x66) for the three body chains, 6 for every listed sprite. */
static inline void pair_frames_soft(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 6;
        p = p->next;
    }
}

/* Full frame values for the three body chains, 0x10 for every listed sprite. */
static inline void pair_frames_full(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 0x10;
        p = p->next;
    }
}

/*
 * Hero A's partner window: each frame it steps hero A, moves hero B onto it, and while the
 * window is open (progress between lead14 and end) waits for a held key (gSys.held bits 1-2)
 * to pick a pose and play the pair frames. The timer's high nibble records the choice; once
 * the window passes, the matching state is set from it (hero_a_place_jump_arc or
 * hero_a_ready_place_mode). When motion is done, hero A's rate is reset and it moves on to
 * hero_a_active_fx_start_step.
 */
void hero_a_partner_action_b054(struct Actor *owner)
{
    struct ActorPart *hero_a;
    struct Actor *a_body;
    struct Actor *b_body;
    struct Actor *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead_far;
    s32 lead_near;

    hero_a = gWorld->slots[HERO_SLOT_A];
    a_body = &hero_a->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = owner->owner;
    end = 0x4000;
    full = 0x4000;
    step_motion(a_body);
    b_body->posX = a_body->posX;
    b_body->posY = a_body->posY;
    rate = a_body->motionStart;
    lead_far = end - rate * 20;
    lead_near = end - rate * 14;
    end += rate * 8;

    if (a_body->progress < end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_far))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            pair_frames_soft(a_body, b_body, partner);
        else
            pair_frames_full(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, lead_near, end))
    {
        u32 kind;

        set_body_part((struct SpriteObj *)b_body, 2, 0x18, 0, 0);
        kind = gWorld->mode.byte & 0xC0;
        if (kind == 0x80)
            set_body_part((struct SpriteObj *)a_body, 1, -0x18, 0, 0);
        else if (kind == 0x40)
            set_body_part((struct SpriteObj *)a_body, 0xFF000000, -0x18, 0, 0);

        if ((gWorld->mode.byte & 0xC0) != 0 && (gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(7, a_body, -0x24, 0);
            obj_free_parts((struct SpriteObj *)b_body);
            obj_free_parts((struct SpriteObj *)a_body);
            pair_mode_set(1);
            if (!pair_mode_other(1))
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    pair_frames_full(a_body, b_body, partner);
                else
                    pair_frames_full(a_body, b_body, partner);
                display_flush();
            }
            HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x3000;
        }
        else if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, b_body, 0x2E, -8);
            obj_free_parts((struct SpriteObj *)b_body);
            obj_free_parts((struct SpriteObj *)a_body);
            pair_mode_set(2);
            if (!pair_mode_other(2))
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    pair_frames_full(a_body, b_body, partner);
                else
                    pair_frames_full(a_body, b_body, partner);
                display_flush();
            }
            HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(a_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, end))
    {
        pair_mode_set(2);
        HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            pair_frames_full(a_body, b_body, partner);
        else
            pair_frames_full(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)b_body);
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (a_body->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    pair_mode_set(2);
    if (pair_mode_other(2))
        goto after_zero;

    HERO_WORK(a_body)->timing = (HERO_WORK(a_body)->timing & 0xFFF) | 0x1000;
    obj_free_parts((struct SpriteObj *)a_body);
    if ((gWorld->flagsC.byte & 8) != 0)
        pair_frames_full(a_body, b_body, partner);
    else
        pair_frames_full(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b_body);
    body_set_pose(6, b_body, 0x2E, -8);

after_zero:
    {
        s32 tmode = HERO_WORK(a_body)->timing >> 12;

        if (tmode != 0 && step_in_window(a_body, full, end))
        {
            if (tmode == 2)
            {
                HERO_WORK(a_body)->timing &= 0xFFF;
                owner->state = (void (*)(struct Actor *))hero_a_place_jump_arc;
                ((void (*)(struct Actor *))owner->state)(owner);
                return;
            }
            if (tmode == 3)
            {
                HERO_WORK(a_body)->timing &= 0xFFF;
                owner->state = (void (*)(struct Actor *))hero_a_ready_place_mode;
                ((void (*)(struct Actor *))owner->state)(owner);
                return;
            }
        }
    }

    if (step_reached(a_body, 0x4000))
    {
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action((struct SpriteObj *)a_body, 0xB, 0x2033, 0);
            a_body->sprite->flags.bits.mode = 1;
        }
    }

    if ((a_body->flags & HERO_FLAG_MOTION_DONE) == 0)
        return;

    set_slot_value(0x7C, -1);
    if (HERO_MODE_ACTIVE(a_body->mode))
    {
        sprite_set_action((struct SpriteObj *)a_body, 0, 0x2024, 0);
        a_body->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(b_body->mode))
    {
        sprite_set_action((struct SpriteObj *)b_body, 0xA, 0x2062, 0);
        b_body->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(a_body->mode))
    {
        place_targets(a_body, a_body->baseX / 0x100 + a_body->ofsX, a_body->baseY / 0x100 + a_body->ofsY, 0x10, -1);
        set_motion_start(a_body, 0x100);
    }
    a_body->motionStart = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 4);
    owner->state = (void (*)(struct Actor *))hero_a_active_fx_start_step;
}

/* Moves hero A on; once its motion is done: sound 0xAF, hero A plays action 7 and hero B action 0xB
   (both one-shot), effect 0x6E3 at hero B (0x1C px ahead, 0x18 up), and hero A starts a 5-frame step
   before the pair goes on to sprite_fx_hero_a_active_link_partner. */
void hero_a_active_fx_start_step(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    step_motion(body_a);
    if ((body_a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 7, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        effect_spawn_at(0x6E3, body_b->posX / 0x100 + 0x1C, body_b->posY / 0x100, body_b->posZ / 0x100 + 0x18, body_b);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 5);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))sprite_fx_hero_a_active_link_partner;
    }
}

/* Advances hero A's progress towards the partner. Once it's done: plays sound 0x7D, resets A's scale,
   resolves A's contact with the partner and counts it, spawns effect 0x2FE6 at the partner (0x14 to
   its left, height 16) if its data has flagsF6 > 0 or flags111 bit 1, and goes on to
   hero_a_sprite_place_pose5. */
void sprite_fx_hero_a_active_link_partner(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *partner = body->owner;
    struct ActorPart *partnerData;

    state_stack_advance_progress(body_a);
    if ((body_a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x7D, -1);
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x0403218A);
        body_a->count++;
        partnerData = partner->part;
        if (partnerData->hp > 0 || (partnerData->unk111 & 2) != 0)
        {
            /* partner's spot, 24.8 fixed point to whole units */
            s32 fxX = partner->baseX / 0x100 + partner->ofsX - 0x14;
            s32 fxY = partner->baseY / 0x100 + partner->ofsY;
            effect_spawn_at(0x2FE6, fxX, fxY, 0x10, partner);
        }
        body->state = (void (*)(struct Actor *))hero_a_sprite_place_pose5;
    }
}

/* Once hero A's animation has finished, sends it on a jump (speed 0x500) to 32 px left of its own
   target point, landing 4 above it, plays action 5 one-shot (image 0x2000, or 0x204D when its data
   has a pose index) and goes on to hero_pair_a_active_place_finish. */
void hero_a_sprite_place_pose5(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            /* 24.8 fixed point to whole units */
            place_targets(body_a, body_a->baseX / 0x100 + body_a->ofsX - 0x20, body_a->baseY / 0x100 + body_a->ofsY, 0, -1);
            body_a->arcHeight = body_a->baseZ / 0x100 + 4;
            set_motion_offsets(body_a, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_pair_a_active_place_finish;
    }
}

/* Steps hero A's motion; once it has finished, hands hero B to hero_b_anim_c_then_clear, then sends
   hero A back to its home spot, gives it its idle pose facing along its span, and hands it to
   enter_finish_rebuild. */
void hero_pair_a_active_place_finish(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 flip;

    step_motion(body_a);
    if ((body_a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
            body_b->state = (void (*)(struct Actor *))hero_b_anim_c_then_clear;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            /* home position, 24.8 fixed point to whole units */
            data = body_a->part;
            place_targets(body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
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
                flip = 0;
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
    }
}

/* Once hero B's animation has finished: plays sound 0x2B, gives B action 5 (its pose variant)
   facing mirrored, sends it to 24 px left of its target, 32 px up, and moves on to
   hero_b_active_place_finish. */
void hero_b_sprite_place_mirror(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 1;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* 24.8 fixed point to whole units */
            place_targets(body_b, body_b->baseX / 0x100 + body_b->ofsX - 0x18, body_b->baseY / 0x100 + body_b->ofsY, 0, -1);
            body_b->arcHeight = body_b->baseZ / 0x100 + 0x20;
            set_motion_offsets(body_b, 0x600);
        }
        body->state = (void (*)(struct Actor *))hero_b_active_place_finish;
    }
}

/* Steps hero B's motion; once it has finished, sends hero B back to its home spot, gives it its idle
   pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_b_active_place_finish(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 flip;

    step_motion(body_b);
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* home position, 24.8 fixed point to whole units */
            data = body_b->part;
            place_targets(body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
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
                flip = 0;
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

/* Starts hero A's jump onto the partner body: resets hero B's effect animation, plays sound 0x62,
 * sets A's jump pose (action 9, image 0x2033), aims A at its own x/y on top of the partner (its top
 * height + 6), with a peak of top + 0x900 / (top^2 / 64 + 0x30), and moves on to
 * hero_a_jump_step_bc114. */
void hero_a_place_jump_arc(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    s32 top;
    s32 topSquared;
    s32 divisor;
    s32 (*div)(s32, s32);

    if (HERO_MODE_ACTIVE(body_b->mode))
        body_b->state = (void (*)(struct Actor *))hero_b_fx_anim_reset;
    set_slot_value(0x62, -1);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 9, 0x2033, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets(body_a, body_a->baseX / 0x100, body_a->baseY / 0x100,
                      partner->baseZ / 0x100 + partner->ofsZ + 6, -1);
        /* the partner's top: its own z offset if it is its data's main body, else its frame's */
        if (partner == (struct Actor *)((u8 *)partner->part + 8))
        {
            top = partner->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)partner, 0);
            top = partner->unk47;
        }
        top += partner->baseZ / 0x100;
        div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        topSquared = top * top;
        if (topSquared < 0)
            topSquared += 0x3F;
        divisor = (topSquared >> 6) + 0x30;
        top += div(0x900, divisor);
        body_a->arcHeight = top;
        set_motion_offsets(body_a, 0x300);
    }
    HERO_WORK(body_a)->timing &= 0xFFF;
    body->state = (void (*)(struct Actor *))hero_a_jump_step_bc114;
}

#define KEY_A 1
#define KEY_B 2

/* World.layerFlags: slow everything down while a timed press is due. */
#define WORLD_SLOW_TIMING 8

/* The top four bits of HeroWork.timing hold the result of a timed button press. */
#define TIMING_PENDING 0
#define TIMING_MISSED  1
#define TIMING_HIT     2
#define TIMING_RESULT(timer) (((timer) >> 12) & 0xF)
#define WITH_TIMING_RESULT(timer, result) (((timer) & 0xFFF) | ((result) << 12))

/* Actor.progress at which a jump lands. */
#define STEP_LANDING 0x4000

/* Slow frame values for the three body chains, 8 for every listed sprite. */
static inline void frames_slow(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x80;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x80;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x80;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 8;
        p = p->next;
    }
}

/* Full frame values for the three body chains, 0x10 for every listed sprite. */
static inline void frames_full(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    struct Actor *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 0x10;
        p = p->next;
    }
}

/* frames_slow or frames_full, by the world's slow-timing flag. */
static inline void frames_by_speed(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
        frames_slow(a, b, partner);
    else
        frames_full(a, b, partner);
}

void hero_a_jump_step_bc114(struct Actor *body)
{
  struct Actor *heroA;
  struct Actor *heroB;
  struct Actor *partner;
  s32 promptStart;
  s32 windowStart;
  s32 hitFrom;
  u16 windowEnd;
  u16 landing;
  heroA = &gWorld->slots[HERO_SLOT_A]->body;
  heroB = &gWorld->slots[HERO_SLOT_B]->body;
  partner = body->owner;
  promptStart = STEP_LANDING;
  windowStart = STEP_LANDING;
  step_motion(heroA);
  {
    s16 rate = heroA->motionStart;
    promptStart -= ((rate << 3) + rate) << 1;
    windowStart += rate * -12;
  }
  hitFrom = windowStart;
  windowEnd = STEP_LANDING;
  landing = STEP_LANDING;
  if (heroA->progress < windowEnd)
  {
    ((struct HeroFlagBits *) (&heroA->flags))->active = 0;
  }
  if (TIMING_RESULT(HERO_WORK(heroA)->timing) != TIMING_PENDING)
  {
    goto judged;
  }
  if (step_reached(heroA, promptStart))
  {
    frames_by_speed(heroA, heroB, partner);
    sprite_objects_draw_obj_tiles(0x4C, 0xC);
  }
  if (step_in_window(heroA, windowStart, windowEnd))
  {
    set_body_part((struct SpriteObj *)heroA, 1, 0x18, 4, 1);
    if ((gSys.keys[1].pressed & KEY_A) != 0)
    {
      body_set_pose(2, heroA, -8, -0x24);
      HERO_WORK(heroA)->timing = WITH_TIMING_RESULT(HERO_WORK(heroA)->timing, TIMING_HIT);
    }
  }
  if (TIMING_RESULT(HERO_WORK(heroA)->timing) != TIMING_PENDING)
  {
    goto judged;
  }
  if (step_reached(heroA, landing))
  {
    world_mode_set_bit4();
    HERO_WORK(heroA)->timing = WITH_TIMING_RESULT(HERO_WORK(heroA)->timing, TIMING_MISSED);
    if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
    {
      frames_full(heroA, heroB, partner);
    }
    else
    {
      frames_full(heroA, heroB, partner);
    }
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    goto judged;
  }
  if (heroA->progress > landing)
  {
    goto judged;
  }
  if ((gSys.keys[1].pressed & KEY_A) == 0)
  {
    if ((gSys.keys[1].pressed & (KEY_A | KEY_B)) == 0)
    {
      goto judged;
    }
  }
  world_mode_set_bit4();
  if ((gWorld->mode.bits.m2 & (~1)) != 0)
  {
    goto judged;
  }
  HERO_WORK(heroA)->timing = WITH_TIMING_RESULT(HERO_WORK(heroA)->timing, TIMING_MISSED);
  if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
  {
    frames_full(heroA, heroB, partner);
  }
  else
  {
    frames_full(heroA, heroB, partner);
  }
  display_flush();
  obj_free_parts((struct SpriteObj *)heroA);
  body_set_pose(6, heroA, -8, -0x24);
  judged:
  {
    s32 result = TIMING_RESULT(HERO_WORK(heroA)->timing);
    if (((result != TIMING_PENDING) && step_in_window(heroA, hitFrom, landing)) && (result == TIMING_HIT))
    {
      if (HERO_MODE_ACTIVE(heroA->mode))
      {
        heroA->state = (void (*)(struct Actor *))hero_a_link_partner_anim;
      }
      return;
    }
  }

  if (step_reached(heroA, promptStart) && HERO_MODE_ACTIVE(heroA->mode))
  {
    sprite_set_action((struct SpriteObj *)heroA, 10, 0x2033, 0);
    heroA->sprite->flags.bits.mode = 0;
  }
  if ((heroA->flags & HERO_FLAG_MOTION_DONE) == 0)
  {
    return;
  }
  set_slot_value(0x65, -1);
  if (HERO_MODE_ACTIVE(heroA->mode))
  {
    sprite_set_action((struct SpriteObj *)heroA, 3, 0x2033, 0);
    heroA->sprite->flags.bits.mode = 0;
  }
  if (HERO_MODE_ACTIVE(heroA->mode))
  {
    place_targets(heroA, (heroA->baseX / 0x100) + heroA->ofsX, (heroA->baseY / 0x100) + heroA->ofsY, 0, -1);
    set_motion_speed_aux(heroA, 0, 0x66);
  }
  body->state = (void (*)(struct Actor *))hero_a_z_cross_link_fx;
}

/* HeroData.flags111 bit: damage that would defeat it doesn't. */
#define HERO_DATA_FLAG_SURVIVES 0x02

/* sprite_set_action ids for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F



/* Hero A drops onto its target (body->partner). The frame its height crosses 4 pixels below the
   target's top, the attack hits (resolve_contact_action) and a target that survives gets effect
   0x6E3. When the drop ends: sound 0x2E, landing dust (effect 0x1E), action 0x2033, then
   hero_a_wait_visible_anim_33. */
void hero_a_z_cross_link_fx(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[HERO_SLOT_A];
    struct Actor *a = &heroA->body;
    struct Actor *target = body->owner;
    s32 hitZ;
    s32 x;
    s32 y;
    s32 mode;

    step_motion_scaled(a);
    hitZ = target->baseZ + ((s32)target->ofsZ << 8) - 0x400;
    if ((a->posZ - hitZ) * (a->baseZ - hitZ) < 0)
    {
        ((struct HeroCcBits *)&heroA->body.cc)->low = 0;
        heroA->body.scale = 0x100;
        resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)target, 0, 0, 0x0403228A);
        a->count++;
        if (target->part->hp > 0 || (target->part->unk111 & HERO_DATA_FLAG_SURVIVES))
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6E3, x, y, 0x14, target);
        }
    }
    if (a->flags & HERO_FLAG_MOTION_DONE)
    {
        set_slot_value(0x2E, -1);
        effect_spawn_at(0x1E, a->posX / 0x100, a->posY / 0x100 + 2, a->posZ / 0x100, a);
        mode = a->mode & 6;
        if (mode == 2 || mode == 4)
        {
            sprite_set_action((struct SpriteObj *)a, 5, 0x2033, 0);
            a->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_wait_visible_anim_33;
    }
}

// Once hero A's sprite has flag 8 set, both heroes (B first, each only in body mode 2 or 4) are
// put at their data's target (8.8 fixed point), start moving at speed 0x400, take the standing
// action (0x2002 unposed, 0x204F posed) facing along their span, and hand over to
// finish_rebuild_checked.
void hero_pair_place_finish_a_sprite(void)
{
    struct ActorPart *hero_a;
    struct ActorPart *hero_b;
    struct Actor *body_a;
    struct Actor *body_b;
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
        // Hero B: place at the target and start moving.
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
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
            place_targets(body_b, x, y, h, -1);
            set_motion_start(body_b, 0x400);
        }
        // Standing action, mirrored when span.a >= span.b.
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

        // Hero A: the same.
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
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
    }
}

/* Hero B's part of hero A's jump onto the partner (set by hero_a_place_jump_arc): sound 0x62,
   effect 0x5DF at hero B, and an active hero B plays action 3 (images 0x2062) in sprite mode 1.
   Clears its unk74/unk75, then waits in hero_b_active_place_action. */
void hero_b_fx_anim_reset(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    u32 mode;

    set_slot_value(0x62, -1);
    effect_spawn_at(0x5DF, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
    mode = body_b->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 3, 0x2062, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    body_b->drawGroup = 0;
    body_b->drawDepth = 0;
    body->state = (void (*)(struct Actor *))hero_b_active_place_action;
}

/* Once hero B's animation has finished: sound 0x53, and an active hero B hops (arc 0x18 high, speed
   0x400) back to 0x20 pixels left of its own target plus its offsets, then plays action 5 and goes
   on with hero_b_fx_and_end. */
void hero_b_active_place_action(struct Actor *body)
{
    struct ActorPart *hero_b;
    struct Actor *body_b;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;
    u16 arcHeight;

    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            // Own target, 8.8 fixed point rounded toward 0.
            tx = body_b->baseX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + hero_b->body.ofsX - 0x20;
            ty = body_b->baseY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + hero_b->body.ofsY;
            place_targets(body_b, x, y, 0, -1);
            arcHeight = 0x18;
            hero_b->body.arcHeight = arcHeight;
            set_motion_offsets(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = (void (*)(struct Actor *))hero_b_fx_and_end;
            start_action_5(body_b);
        }
    }
}

/* Sets the top bits of the world's mode byte, then, if hero A is active on the field, places hero A's body at its
   target (rounded from 8.8 to whole pixels, plus its offsets), sets its height to 0x18 and its motion offsets to 0x300.
   Afterwards the body waits in hero_pair_b_follow_partner. */
void hero_a_ready_place_mode(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *heroBody;
    u8 mode;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;
    u16 height;

    mode = gWorld->mode.byte;
    gWorld->mode.byte = mode | 0xC0;
    hero = gWorld->slots[HERO_SLOT_A];
    heroBody = &hero->body;
    if (HERO_MODE_ACTIVE(hero->body.mode))
    {
        tx = heroBody->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + heroBody->ofsX;
        ty = heroBody->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + heroBody->ofsY;
        place_targets(heroBody, x, y, 0x17, -1);
        height = 0x18;
        hero->body.arcHeight = height;
        set_motion_offsets(heroBody, 0x300);
    }
    body->state = (void (*)(struct Actor *))hero_pair_b_follow_partner;
}

/* Moves hero A on to its jump target. Once it gets there: hero A loops action 1 of sprite 0x2024,
   hero B (if active) runs to 0x18 px right of the target (body->partner) at speed 0x166, hero B's
   timer loses its top 4 bits, and hero_b_step_window_bcd28 takes over. */
void hero_pair_b_follow_partner(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;
    struct Actor *body_b;
    struct Actor *target;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    target = body->owner;
    step_motion(body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 1, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* 8.8 fixed point to pixels, rounding towards zero */
            tx = target->baseX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + target->ofsX + 0x18;
            ty = target->baseY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + target->ofsY;
            place_targets(body_b, x, y, 0, -1);
            set_motion_start(body_b, 0x166);
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_window_bcd28;
    }
}

/* Hero B step window: the window is set by the hero's rate (the lead-in, the start and
   the end); the A key or B key inside it sets the pose and the timer, a reached step
   ends it, and a timer mode above 1 hands over to the partner link. Otherwise both
   heroes get their next animation and the rate for the next state. */
void hero_b_step_window_bcd28(struct Actor *body)
{
    struct Actor *a_body;
    struct ActorPart *heroB;
    struct Actor *b_body;
    struct Actor *partner;
    s32 step_end;
    s32 rate;
    s32 lead_far;
    s32 lead_near;
    s32 step_full;
    void (*fn)(struct Actor *);

    a_body = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    b_body = &heroB->body;
    partner = body->owner;
    step_end = 0x4000;
    step_motion(b_body);
    rate = (s16)b_body->motionStart;
    lead_far = step_end - rate * 30;
    step_full = lead_near = step_end - (((((rate << 1) + rate) << 2) + rate) << 1);
    step_end -= rate * 14;

    if (b_body->progress < step_end)
        ((struct HeroFlagBits *)&b_body->flags)->active = 0;

    if ((HERO_WORK(b_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, lead_far))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_25(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, lead_near, step_end))
    {
        set_body_part((struct SpriteObj *)b_body, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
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
            HERO_WORK(b_body)->timing = (HERO_WORK(b_body)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(b_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, step_end))
    {
        world_mode_set_bit5();
        HERO_WORK(b_body)->timing = (HERO_WORK(b_body)->timing & 0xFFF) | 0x1000;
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

    HERO_WORK(b_body)->timing = (HERO_WORK(b_body)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b_body);

after_zero:
    {
        /* a timer mode above 1 inside the window links to the partner */
        s32 timer_mode = HERO_WORK(b_body)->timing >> 12;
        if (timer_mode != 0 && step_in_window(b_body, step_full, step_end) && timer_mode > 1)
        {
            HERO_WORK(b_body)->timing &= 0xFFF;
            fn = hero_b_link_partner_fx_rate;
            body->state = (void (*)(struct Actor *))fn;
            fn(body);
            return;
        }
    }

    if ((b_body->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action((struct SpriteObj *)b_body, 0xD, 0x2062, 0);
            b_body->sprite->flags.bits.mode = 0;
        }
        b_body->drawGroup = 0;
        b_body->drawDepth = 0;
        if (HERO_MODE_ACTIVE(b_body->mode))
            b_body->state = (void (*)(struct Actor *))hero_b_wait_visible_anim_e;
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action((struct SpriteObj *)a_body, 9, 0x2024, 0);
            a_body->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            a_body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 5);
            a_body->progress = 0;
            ((struct HeroFlagBits *)&a_body->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_link_partner_fx;
    }
}

/* Hero A moves on (state_stack_advance_progress) until its motion is done; then the hit lands on its
   target (body->partner): sound 0x7E, attack 0x0403238A resolved and counted, and a target that
   survives gets effect 0 at its position. Next state: hero_a_sprite_place_pose6. */
void hero_a_link_partner_fx(struct Actor *body)
{
    struct ActorPart *heroA;
    struct Actor *a;
    struct Actor *target;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;

    heroA = gWorld->slots[HERO_SLOT_A];
    a = &heroA->body;
    target = body->owner;
    state_stack_advance_progress(a);
    if ((heroA->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x7E, -1);
        ((struct HeroCcBits *)&heroA->body.cc)->low = 0;
        a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)target, 0, 0, 0x0403238A);
        a->count = a->count + 1;
        if (target->part->hp > 0 || (target->part->unk111 & HERO_DATA_FLAG_SURVIVES) != 0)
        {
            // Target position, 8.8 fixed point rounded toward 0.
            tx = target->baseX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + target->ofsX;
            ty = target->baseY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + target->ofsY;
            effect_spawn_at(0, x, y, 0, target);
        }
        body->state = (void (*)(struct Actor *))hero_a_sprite_place_pose6;
    }
}

/* Once hero A's animation has finished: an active hero A hops (arc 2 above its target, speed 0x300)
   back to 0x20 pixels left of its own target plus its offsets, playing action 6 of its pose
   (0x2000, or 0x204D when it has a pose index). Then hero_a_slot_pose_anim lands it. */
void hero_a_sprite_place_pose6(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    if ((body_a->sprite->flags.byte & 8) != 0) /* animation done */
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            // Own target, 8.8 fixed point rounded toward 0.
            tx = body_a->baseX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + hero_a->body.ofsX - 0x20;
            ty = body_a->baseY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + hero_a->body.ofsY;
            place_targets(body_a, x, y, 0, -1);
            tz = body_a->baseZ;
            if (tz < 0)
                tz += 0xFF;
            hero_a->body.arcHeight = (tz >> 8) + 2;
            set_motion_offsets(body_a, 0x300);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_slot_pose_anim;
    }
}

/*
 * Hero A's pose animation step. Once the body reaches its motion target, it sets slot 0x2E. If the
 * body is on the field, it starts the sprite's action 8 (the posed image when the data has a pose
 * index) and sets the sprite to mode 1. Then the body moves on to hero_a_place_pose_finish.
 */
void hero_a_slot_pose_anim(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    step_motion(body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 8, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 8, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_place_pose_finish;
    }
}

/*
 * Follows hero_a_slot_pose_anim: once hero A's animation has finished, an active hero A walks back
 * to its data's home spot (8.8 fixed point, speed 0x400), stands (posed when it has a pose) facing
 * along its span, and is handed to enter_finish_rebuild.
 */
void hero_a_place_pose_finish(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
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
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x400);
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
            enter_finish_rebuild(body_a);
        }
    }
}

/*
 * Waits for hero B's animation to finish. Then an active hero B is sent off to the right of
 * the focus object (0x110 pixels past its last X, at its own Y offset), stands (posed when it
 * has a pose) facing along its span, and the owner moves on to hero_b_step_place_pose_finish.
 */
void hero_b_place_last_pose(struct Actor *owner)
{
    struct World *world;
    struct ActorPart *hero_b;
    struct Actor *body_b;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 offsetY;
    s32 x;
    s32 y;

    world = gWorld;
    hero_b = world->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            offsetY = body_b->baseY;
            if (offsetY < 0)
                offsetY += 0xFF;
            offsetY >>= 8;
            x = (s16)obj_last_x(focus_obj()) + 0x110;
            y = (s16)obj_last_y(focus_obj()) + offsetY;
            place_targets(body_b, x, y, 0, -1);
            set_motion_start(body_b, 0x400);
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
        owner->state = (void (*)(struct Actor *))hero_b_step_place_pose_finish;
    }
}

/*
 * Follows hero_b_place_last_pose: steps hero B's motion off to the right. Once it arrives, hero B
 * jumps 0x130 pixels back to the left and, while active on the field, walks back to its data's
 * home spot (speed 0x400), stands (posed when it has a pose) facing along its span, and is handed
 * to enter_finish_rebuild.
 */
void hero_b_step_place_pose_finish(struct Actor *body)
{
    struct ActorPart *hero_b;
    struct Actor *body_b;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    step_motion(body_b);
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        body_b->posX = body_b->posX - 0x13000;
        body_b->baseX = body_b->posX;
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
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
            enter_finish_rebuild(body_b);
        }
    }
}

/* Hero A's first hit on its target (owner->partner): the target can't be defeated by it (flags111
   bit 1), the attack 0x0403248A is resolved and counted, and a surviving target gets effect 0x733.
   Then the A-press count (unkA4) and its deadline (unkA8) are reset, an active hero A plays action
   0x2033, and the next state is hero_a_place_at_partner_rate. */
void hero_a_link_partner_anim(struct Actor *owner)
{
    struct ActorPart *heroA;
    struct Actor *a;
    struct Actor *target;
    s32 tx;
    s32 ty;
    s32 x;
    s32 y;

    heroA = gWorld->slots[HERO_SLOT_A];
    a = &heroA->body;
    target = owner->owner;
    ((struct HeroFlag111Bits *)&target->part->unk111)->bit1 = 1;
    ((struct HeroCcBits *)&heroA->body.cc)->low = 0;
    a->scale = 0x100;
    resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)target, 0, 0, 0x0403248A);
    a->count = a->count + 1;
    if (target->part->hp > 0 || (target->part->unk111 & HERO_DATA_FLAG_SURVIVES) != 0)
    {
        tx = target->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = (tx >> 8) + target->ofsX;
        ty = target->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = (ty >> 8) + target->ofsY;
        effect_spawn_at(0x733, x, y, 0x10, target);
    }
    a->paramA8 = a->progress + 0x28000;
    a->paramA4 = 0;
    if (HERO_MODE_ACTIVE(a->mode))
    {
        sprite_set_action((struct SpriteObj *)a, 1, 0x2033, 0);
        a->sprite->flags.bits.mode = 0;
    }
    set_body_part((struct SpriteObj *)a, 1, 0x18, 4, 0);
    owner->state = (void (*)(struct Actor *))hero_a_place_at_partner_rate;
}

/* State: if hero A is on the field, starts its move (speed 0x400) to its own target x/y at the
   partner's height; restarts its progress at a rate of 0x4000 / 50 a frame with the done flag
   (HERO_FLAG_MOTION_DONE) clear, sets its body part, and continues in hero_a_press_link_080bdbb0. */
void hero_a_place_at_partner_rate(struct Actor *owner)
{
    struct ActorPart *heroA;
    struct Actor *a;
    struct Actor *partner;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    heroA = gWorld->slots[HERO_SLOT_A];
    a = &heroA->body;
    partner = owner->owner;
    if (HERO_MODE_ACTIVE(heroA->body.mode))
    {
        tx = a->baseX;
        if (tx < 0)
            tx += 0xFF;
        x = tx >> 8;
        ty = a->baseY;
        if (ty < 0)
            ty += 0xFF;
        y = ty >> 8;
        tz = partner->baseZ;
        if (tz < 0)
            tz += 0xFF;
        z = tz >> 8;
        place_targets(a, x, y, z, -1);
        set_motion_start(a, 0x400);
    }
    if (HERO_MODE_ACTIVE(a->mode))
    {
        a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 50);
        a->progress = 0;
        ((struct HeroFlagBits *)&a->flags)->active = 0;
    }
    set_body_part((struct SpriteObj *)a, 1, 0x18, 4, 0);
    owner->state = (void (*)(struct Actor *))hero_a_press_link_080bdbb0;
}

/* Hero A counts its own presses; enough of them (or a long enough press) link it to the partner
   and drop it into the finish state. Once the link is active, both heroes are placed back at
   their targets, or hero A gets a target beside its own and moves on to the pose animation. */
void hero_a_press_link_080bdbb0(struct Actor *body)
{
    struct ActorPart *heroA;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *partner;
    struct Sprite *sprite;
    struct HeroSpan *span;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_motion(bodyA);
    set_body_part((struct SpriteObj *)bodyA, 1, 0x18, 4, 0);
    if (gSys.keys[1].pressed & 1)
        bodyA->paramA4++;
    if (((s16)bodyA->motionSpeed == 0x100 && bodyA->paramA4 > 0) || bodyA->paramA4 > 2)
    {
        body_set_pose(2, bodyA, -8, -0x24);
        ((struct HeroCcBits *)&bodyA->cc)->low = 0;
        bodyA->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)bodyA, (struct PartnerObj *)partner, 0, 0, 0x0403248A);
        bodyA->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            s32 x;
            s32 y;
            x = partner->baseX;
            if (x < 0)
                x += 0xFF;
            x >>= 8;
            x += partner->ofsX;
            y = partner->baseY;
            if (y < 0)
                y += 0xFF;
            y >>= 8;
            y += partner->ofsY;
            effect_spawn_at(0x733, x, y, 0x10, partner);
        }
        bodyA->paramA8 = bodyA->progress + 0x28000;
        bodyA->paramA4 = 0;
    }
    if (bodyA->paramA8 < bodyA->progress)
        ((struct HeroFlagBits *)&bodyA->flags)->active = 1;
    if (!(bodyA->flags & HERO_FLAG_MOTION_DONE))
        return;

    set_slot_value(0x88, -1);
    if (gWorld->flagsC.byte & 8)
        body_speed_100(bodyA, bodyB, partner);
    else
        body_speed_100(bodyA, bodyB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)bodyA);
    ((struct HeroFlag111Bits *)&partner->part->unk111)->bit1 = 0;
    if (partner->part->hp == 0)
        obj_stop(partner);

    if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
    {
        struct ActorPart *data = bodyB->part;
        s32 t;
        s32 x;
        s32 y;
        s32 h;
        t = data->targetX;
        if (t < 0)
            t += 0xFF;
        x = t >> 8;
        t = data->targetY;
        if (t < 0)
            t += 0xFF;
        y = t >> 8;
        t = data->targetH;
        if (t < 0)
            t += 0xFF;
        h = t >> 8;
        place_targets(bodyB, x, y, h, -1);
        set_motion_start(bodyB, 0x400);
    }
    if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
    {
        if (bodyB->part->slot == -1)
                    sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
          else
              sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
        sprite = bodyB->sprite;
        {
            s32 flip = 0;
            span = &HERO_WORK(bodyB)->span;
            if (span->a >= span->b)
                flip = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
        }
        bodyB->sprite->flags.bits.mode = 0;
    }
    if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
    {
        bodyB->state = 0;
        enter_finish_rebuild(bodyB);
    }

    if (bodyA->posZ == 0)
    {
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            struct ActorPart *data = bodyA->part;
            s32 t;
            s32 x;
            s32 y;
            s32 h;
            t = data->targetX;
            if (t < 0)
                t += 0xFF;
            x = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xFF;
            y = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xFF;
            h = t >> 8;
            place_targets(bodyA, x, y, h, -1);
            set_motion_start(bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->part->slot == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            sprite = bodyA->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(bodyA)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            bodyA->sprite->flags.bits.mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
    else
    {
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            s32 x;
            s32 y;
            x = bodyA->baseX;
            if (x < 0)
                x += 0xFF;
            x >>= 8;
            x += bodyA->ofsX;
            y = bodyA->baseY;
            if (y < 0)
                y += 0xFF;
            y >>= 8;
            y += bodyA->ofsY;
            place_targets(bodyA, x, y, 0, -1);
            set_motion_speed_aux(bodyA, 0, 0x66);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->part->slot == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 6, 0x204D, 0);
            bodyA->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_active_slot_pose_anim;
    }
}

struct HeroSlot
{
    u8 filler0[0x1C];
    u8 bits1C;
    u8 bits1D;
};

/* HeroSlot.bits1C: this part is the main part of a multi-part object */
#define HERO_SLOT_MAIN_PART 0x80

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

static inline void *world_tracked_obj(void)
{
    return gWorld->focus24C;
}

extern const u8 gUnk_0800E210[];

/* Plays hero A's pose animation step; once its progress is done (flags bit 0x20) it clears slot
 * 0x2E's value and, for the two pose modes (mode & 6 == 2 or 4), starts the pose action on its
 * sprite (the pose index -1 picks the plain action 0x2000), marks the sprite, and moves the body
 * on to hero_a_place_pose_finish_2. */
void hero_a_active_slot_pose_anim(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    step_motion_scaled(body_a);
    if ((body_a->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 8, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 8, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_place_pose_finish_2;
    }
}

/* State: once hero A's animation ends, sends A back to its home spot (speed 0x400), gives it its
   idle pose (art 0x2002, or 0x204F when it has a pose) mirrored unless span.a < span.b, and
   hands it to enter_finish_rebuild. */
void hero_a_place_pose_finish_2(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 tx;
    s32 ty;
    s32 th;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            // Home position, 8.8 fixed point rounded toward 0.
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
            place_targets(body_a, x, y, h, -1);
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
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}

/*
 * Hero B links up with the partner: the partner can't be defeated by the hit (flags111 bit 1)
 * and is marked linked, and a partner already on the ground (targetZ 0) moves on to
 * hero_a_join_partner_next. Hero B gets effect 0x5DF at its position and, while active, plays
 * action 0x2062 and starts an 8-frame motion. The next state is hero_b_follow_partner_offset.
 */
void hero_b_link_partner_fx_rate(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 1;
    partner->paramA8 = 1;
    if (partner->baseZ == 0)
    {
        if (HERO_MODE_ACTIVE(partner->mode))
            partner->state = (void (*)(struct Actor *))hero_a_join_partner_next;
    }
    effect_spawn_at(0x5DF, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 4, 0x2062, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    body_b->drawGroup = 0;
    body_b->drawDepth = 0;
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        /* progress runs from 0 to 0x4000 in 8 frames */
        body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_follow_partner_offset;
}

/* Advances hero B's motion progress. While the partner is linked, it moves on to
 * hero_a_join_partner_next (if active) once hero B's z offset scaled by the progress
 * (ofsZ * progress / 0x4000) passes the partner's height. When the motion is done (flags bit 5),
 * hero B (if active) heads for the partner's position plus the partner's offset and plays
 * action 5, and the step continues with hero_b_ratio_release_a. */
void hero_b_follow_partner_offset(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(body_b);
    if ((u32)partner->paramA8 != 0)
    {
        if ((partner->baseZ << 6) < hero_b->body.ofsZ * hero_b->body.progress)
        {
            if (HERO_MODE_ACTIVE(partner->mode))
                partner->state = (void (*)(struct Actor *))hero_a_join_partner_next;
        }
    }
    if ((body_b->flags & 0x20) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX, partner->baseY / 0x100 + partner->ofsY, 0, -1);
            body_b->arcHeight = 0x20;
            set_motion_offsets(body_b, 0x600);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_ratio_release_a;
    }
}

/* Each frame: steps hero B, and when its progress reaches the release point
 * (wideHi << 14 / wideLo), drops the partner link and sets B's release pose.
 * Once B is grounded (flags bit 0x20), it returns A to its idle action and
 * hands this body over to hero_a_timer_step_080be698. */
void hero_b_ratio_release_a(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    u32 wide_lo;
    u32 wide_hi;
    u32 *partner_link;
    s32 reached;
    s32 release_step;
    s32 top_z;
    s32 progress;

    step_motion(body_b);
    wide_lo = hero_b->body.dhStep;
    wide_hi = hero_b->body.ground;
    release_step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(wide_hi << 14, wide_lo);
    if (HERO_WORK(&hero_b->body)->step > release_step)
        reached = FALSE;
    else
    {
        progress = hero_b->body.progress;
        reached = TRUE;
        if (progress < release_step)
            reached = FALSE;
    }
    partner_link = &partner->paramA8;
    if (reached != FALSE)
    {
        if (*partner_link != 0)
        {
            *partner_link = 0;
            body_set_pose(6, body_b, 0x2E, 8);
            ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if (*partner_link != 0)
    {
        top_z = body_b->posZ + body_b->ofsZ;
        if (partner->baseZ < top_z)
        {
            if (HERO_MODE_ACTIVE(partner->mode))
                partner->state = (void (*)(struct Actor *))hero_a_join_partner_next;
        }
    }
    if ((body_b->flags & 0x20) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 1, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xA);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        HERO_WORK(body_a)->timing &= 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_timer_step_080be698;
    }
}

/* Per frame while hero A is in its timed phase (entered from hero_b_ratio_release_a): steps A's
 * progress, redraws both heroes until A reaches the end point (0x4000), and watches the player's keys
 * and the world mode. The top 4 bits of body_a->timer hold the phase: 1 = reached the end, 2 = a key
 * was pressed; a phase above 1 hands over to hero_a_effect_link_rate_next. When A is grounded
 * (flags bit 0x20), it hands the body on to hero_a_place_offset_speed. */
void hero_a_timer_step_080be698(struct Actor *body)
{
    struct Actor *body_a;
    struct Actor *body_b;
    struct Actor *partner;
    s32 end;
    s32 start;
    void (*fn)(struct Actor *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    end = 0x4000;
    start = 0;
    state_stack_advance_progress(body_a);

    if (body_a->progress < end)
    {
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }

    if ((HERO_WORK(body_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, start))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_25(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, start, end))
    {
        set_body_part((struct SpriteObj *)body_a, 1, -0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(1, body_a, -0x2A, 0x10);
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
            HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(body_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, end))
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

    if (body_a->progress > end)
        goto after_zero;

    if ((((struct HeroSysKeys *)&gSys)->keys & 1) == 0 && (gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, -0x2A, 0x10);

after_zero:
    {
        s32 timer_mode = HERO_WORK(body_a)->timing >> 12;
        if (timer_mode != 0 && step_in_window(body_a, start, end) && timer_mode > 1)
        {
            HERO_WORK(body_a)->timing &= 0xFFF;
            fn = hero_a_effect_link_rate_next;
            body->state = (void (*)(struct Actor *))fn;
            fn(body);
            return;
        }
    }

    if ((body_a->flags & 0x20) == 0)
        return;

    if (HERO_MODE_ACTIVE(body_b->mode))
        body_b->state = (void (*)(struct Actor *))hero_b_start_anim_f;
    body = body_a;
    if (HERO_MODE_ACTIVE(body->mode))
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0x2024, 0);
        body->sprite->flags.bits.mode = 1;
    }
    body->state = (void (*)(struct Actor *))hero_a_place_offset_speed;
}

/* State: once hero A's animation ends, sends A (while on the field) from where it stands to its
   point plus its own offset (ofsX, ofsY) at height 0, starting at speed 0 with acceleration 0x66,
   plays action 6 (art 0x2000, or 0x204D when it has a pose) and goes on to
   hero_a_active_slot_pose_anim_2. */
void hero_a_place_offset_speed(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;

    if ((body_a->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            place_targets(body_a, body_a->baseX / 0x100 + hero_a->body.ofsX, body_a->baseY / 0x100 + hero_a->body.ofsY, 0, -1);
            set_motion_speed_aux(body_a, 0, 0x66);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 6, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_active_slot_pose_anim_2;
    }
}

/* Hero A's pose animation step: once Hero A's motion finishes (flag 0x20), clears slot 0x2E,
 * sets its sprite action (pose 8, with a different arg when the data has no pose index), marks
 * the sprite's mode bits when the mode is 2 or 4, and advances to the pose-finish state. */
void hero_a_active_slot_pose_anim_2(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;

    step_motion_scaled(hero_a);
    if ((hero_a->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            if (hero_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)hero_a, 8, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)hero_a, 8, 0x204D, 0);
            hero_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_place_pose_finish_3;
    }
}

/*
 * Pair-move state after hero_a_active_slot_pose_anim_2 (same as hero_a_place_pose_finish_2):
 * once hero A's animation has finished and while it is on the field, it heads back to its
 * record's target (24.8 fixed point, rounded toward zero to whole units) at speed 0x400, takes
 * action 0 (0x2002, or 0x204F when it has a pose), faces along its span and ends the move
 * through enter_finish_rebuild.
 */
void hero_a_place_pose_finish_3(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE) != 0)
    {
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
            place_targets(body_a, x, y, h, -1);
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
    }
}

/* Hero A takes the joined object as its partner: unless the object's slot forbids it, play
 * the join effects, find the object's main part if it has several, link it to the joined body,
 * send it back to its home position and continue with step_end_and_partner_next. */
void hero_a_join_partner_next(struct Actor *joined)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *owner;
    struct ActorPart *part;
    s32 flags;
    void (*next)(struct Actor *);

    if ((((struct HeroSlot *)joined->part->info)->bits1D & 0x10) != 0)
    {
        next = 0;
    }
    else
    {
        body_set_pose(2, body_b, 0x2E, 8);
        owner = joined;
        set_slot_value(0x114, -1);
        flags = joined->part->unk111;
        joined->part->unk111 = flags | 8;
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)joined, 0, 0, (s32)(gUnk_0800E210 + 0x237A));
        body_a->count++;
        if (joined->part->hp > 0 || (joined->part->unk111 & 2) != 0)
        {
            s32 fx = joined->baseX / 0x100 + joined->ofsX;
            s32 fy = joined->baseY / 0x100 + joined->ofsY;
            effect_spawn_at(0x2E93, fx, fy, 0x16, joined);
        }
        joined->paramA8 = 0;
        if (joined->part->link != 0)
        {
            /* a multi-part object: data->first starts its list of parts */
            joined->state = 0;
            part = joined->part;
            if ((((struct HeroSlot *)part->info)->bits1C & HERO_SLOT_MAIN_PART) == 0)
            {
                do
                {
                    part = part->link;
                } while ((((struct HeroSlot *)part->info)->bits1C & HERO_SLOT_MAIN_PART) == 0);
            }
            joined = &part->body;
            joined->motionSpeed = owner->motionSpeed;
        }
        joined->owner = owner;
        if (HERO_MODE_ACTIVE(joined->mode))
        {
            place_targets(joined, joined->part->targetX / 0x100, joined->part->targetY / 0x100, joined->part->targetH / 0x100, -1);
            joined->arcHeight = joined->part->targetH / 0x100 + 0x60;
            set_motion_offsets(joined, 0x600);
        }
        next = step_end_and_partner_next;
    }
    joined->state = (void (*)(struct Actor *))next;
}

/* Once hero B's sprite animation has finished (sprite flags bit 3), shifts hero B 0x20 pixels
 * along x, then (if active) sends it toward the tracked object's last position (x + 0x110,
 * y + its own target y), plays the standing pose (action 0) facing along its span and
 * continues with hero_b_step_place_pose_finish. */
void hero_b_shift_place_pose_next(struct Actor *self)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body = &hero_b->body;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 target_y;
    s32 x;
    s32 y;

    if ((body->sprite->flags.byte & 8) != 0)
    {
        body->baseX += 0x20 << 8;
        body->posX = body->baseX;
        if (HERO_MODE_ACTIVE(body->mode))
        {
            target_y = body->baseY;
            if (target_y < 0)
                target_y += 0xFF;
            target_y = target_y >> 8;
            x = (s16)obj_last_x(world_tracked_obj()) + 0x110;
            y = (s16)obj_last_y(world_tracked_obj()) + target_y;
            place_targets(body, x, y, 0, -1);
            set_motion_start(body, 0x400);
        }
        if (HERO_MODE_ACTIVE(body->mode))
        {
            if (body->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body, 0, 0x204F, 0);
            sprite = body->sprite;
            {
                s32 flip = 0;
                span = &HERO_WORK(body)->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            body->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = (void (*)(struct Actor *))hero_b_step_place_pose_finish;
    }
}

/* Hero A links up with the partner: the partner is marked linked, effect 0x2FE6 appears beside hero A
 * (x + 0x1C, z + 0x10) and, while active, hero A plays action 2 (art 0x2025) and starts a 5-frame
 * motion. The next state is hero_a_height_decay_next, which lowers hero A to the ground. */
void hero_a_effect_link_rate_next(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    (body->owner)->paramA8 = 1;
    effect_spawn_at(0x2FE6, body_a->posX / 0x100 + 0x1C, body_a->posY / 0x100, body_a->posZ / 0x100 + 0x10, body_a);
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2025, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        /* progress runs from 0 to 0x4000 in 5 frames */
        body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 5);
        body_a->progress = 0;
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_a_height_decay_next;
}

/* Lowers hero A to the ground over its progress run (set up by hero_a_effect_link_rate_next): each
 * frame its height is scaled by the share of the run still left, so it falls in a straight line
 * and lands when the run ends. Then sound 0x7D plays, hero B (while active) plays action 1
 * (art 0x2062), and the next state is hero_a_random_jitter_rate_next. */
void hero_a_height_decay_next(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    s32 remain;
    s32 newZ;

    state_stack_advance_progress(body_a);
    /* progress still to go to 0x4000; last frame there was `rate` more */
    remain = 0x4000 - body_a->progress;
    if (remain >= 0 && body_a->posZ != 0)
    {
        newZ = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(body_a->posZ * remain, remain + (s16)body_a->motionStart);
    }
    else
    {
        newZ = 0;
    }
    body_a->posZ = newZ;
    /* flags bit 5: the progress run has finished */
    if (body_a->flags & 0x20)
    {
        set_slot_value(0x7D, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 1, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_random_jitter_rate_next;
    }
}

extern s8 gTimerX[][2];
extern s8 gTimerRange[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
void hero_a_random_jitter_rate_next(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    s16 frame;
    s32 jitterX;
    s32 jitterY;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        frame = HERO_WORK(&hero_a->body)->timing & 0xFFF;
        if ((u16)frame <= 3)
        {
            hero_a->body.dy = gTimerX[frame][0];
            hero_a->body.dh = gTimerX[HERO_WORK(&hero_a->body)->timing & 0xFFF][1];
        }
        else
        {
            s8 *box = gTimerRange;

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
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = body_a->dy != 0 ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, body_a->dy) : 0x4000;
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_wait_then_hand_over;
    }
}

/* Hero B's wait step. Pressing A or B while it's active hands over to hero A. Once B's partner is idle and
 * high enough, hero A's timer is cleared and B moves on to hero_a_step_wait_f5c8. */
void hero_wait_then_hand_over(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = body->owner;
    struct Sys *sys;
    s32 randY;
    s32 partnerHeight;

    sys = &gSys;
    if ((sys->keys[1].pressed & 3) != 0)
    {
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            body->state = (void (*)(struct Actor *))hero_a_hand_over;
    }
    if ((void (*)(struct Actor *))partner->state != 0)
    {
        if (partner->baseZ < partner->posZ)
            return;
        randY = body_a->dh;
        partnerHeight = partner->posZ;
        if (partnerHeight < 0)
            partnerHeight += 0xFF;
        partnerHeight = partnerHeight >> 8;
        if (randY < partnerHeight)
            return;
    }
    HERO_WORK(body_a)->timing &= 0xFFF;
    body->state = (void (*)(struct Actor *))hero_a_step_wait_f5c8;
}

/* Hero A waits at its step: it plays the wait frames, takes the link/hand-over keys, and once the timer's mode says so it switches the body to link_partner_and_hero_b or hero_a_hand_over. */
void hero_a_step_wait_f5c8(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    s32 stepEnd;
    s32 stepStart;
    u32 modeBits;
    void (*handler)(struct Actor *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    stepStart = 0;
    state_stack_advance_progress(heroA);

    if (heroA->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepStart))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_25(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, stepStart, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroB, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            obj_free_parts((struct SpriteObj *)heroB);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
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
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(heroA)->timing = (HERO_WORK(heroA)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroB);

after_zero:
    {
        s32 timerMode = HERO_WORK(heroA)->timing >> 12;
        if (timerMode != 0 && step_in_window(heroA, stepStart, stepEnd) && timerMode > 1)
        {
            HERO_WORK(heroA)->timing &= 0xFFF;
            handler = link_partner_and_hero_b;
            body->state = (void (*)(struct Actor *))handler;
            handler(body);
            return;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    modeBits = heroA->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        heroA->motionStart = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 1);
        heroA->progress = 0;
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_a_hand_over;
}

/* Actor.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* Actor.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)
extern const s8 gHandOverJitterStart[][2]; /* x, y jitter for the first frames */
extern s8 gHandOverDriftRange[];
extern const u8 gHandOverLimitTable[];
s32 rand_below(s32 n, u32 seed);


/* Once hero A's progress is done, the partner link is released (sound 0x30) and the hand-over
   starts: hero A takes its pose, rises to height 8 at its target (hovering 0x18) over 15 frames, and
   hero B walks under it over 12 frames. Then hero_b_after_hand_over takes over. */
void hero_a_hand_over(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        partner->paramA8 = 0;
        set_slot_value(0x30, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            s32 x = body_a->baseX / 0x100 + body_a->ofsX;
            s32 y = body_a->baseY / 0x100 + body_a->ofsY;
            u16 hover_height;
            place_targets(body_a, x, y, 8, -1);
            hover_height = 0x18;
            body_a->arcHeight = hover_height;
            set_motion_offsets(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = HERO_RATE_FRAMES(0xF);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            s32 x = body_a->baseX / 0x100 + body_a->ofsX;
            s32 y = body_a->baseY / 0x100 + body_a->ofsY;
            place_targets(body_b, x, y, 0, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->motionStart = HERO_RATE_FRAMES(0xC);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_after_hand_over;
    }
}

/* State after the hand-over: steps both heroes, and once hero B's flag 0x20 is set, switches hero B's
 * sprite to action 0xA when it is in step mode 2 or 4, turns the sprite's mode bit on and flips it
 * to face the other way, then moves on to hero_a_active_setup. */
void hero_b_after_hand_over(struct Actor *body)
{
    struct Actor *heroBodyA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroBodyB = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion(heroBodyA);
    step_motion(heroBodyB);
    if ((heroBodyB->flags & 0x20) != 0)
    {
        if ((heroBodyB->mode & 6) == 2 || (heroBodyB->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBodyB, 0xA, 0x2062, 0);
            heroBodyB->sprite->flags.bits.mode = 1;
        }
        ((struct HeroMirrorBits *)&heroBodyB->sprite->mirror)->flip = 1;
        body->state = (void (*)(struct Actor *))hero_a_active_setup;
    }
}

/* Moves hero A until its motion is done. Then hero A plays action 8 (sprite 0x2033) and hero B
   plays action 0x10 (sprite 0x2062), no longer mirrored. Hero A sets off at speed 0x180 toward its
   data target, offset by (0x10, 0x18, 8), and hero_b_take_a_position takes over. */
void hero_a_active_setup(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    step_motion(body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2033, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0x10, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = (fixedX >> 8) + 0x10;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = (fixedY >> 8) + 0x18;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = (fixedH >> 8) + 8;
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x180);
        }
        body->state = (void (*)(struct Actor *))hero_b_take_a_position;
    }
}

/* Hero B rides along with hero A (same x and y) while A moves. When A's motion is done (sound 0x2B), A is
   placed at its target and jumps (peak 0x20 above it, offsets 0x500) into action 5; hero B (sound 0x38)
   plays action 0x11 with sprite 0x2062 and waits in hero_b_visible_place. */
void hero_b_take_a_position(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    step_motion(body_a);
    body_b->posX = body_a->posX;
    body_b->posY = body_a->posY;
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x2b, -1);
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
            place_targets(body_a, x, y, h, -1);
            fixedH = body_a->part->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            body_a->arcHeight = (fixedH >> 8) + 0x20;
            set_motion_offsets(body_a, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            start_action_5(body_a);
        }
        body = body_b;
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(body->mode))
        {
            sprite_set_action((struct SpriteObj *)body, 0x11, 0x2062, 0);
            body->sprite->flags.bits.mode = 1;
        }
        body_b->drawGroup = 0;
        body_b->drawDepth = 0;
        body->state = (void (*)(struct Actor *))hero_b_visible_place;
    }
}

/* Waits for hero B's animation (action 0x11) to finish. Then hero B is placed at its data target
   and jumps (peak 0x20 above it, offsets 0x500) into action 5, like hero A in
   hero_b_take_a_position. */
void hero_b_visible_place(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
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
            place_targets(body_b, x, y, h, -1);
            fixedH = body_b->part->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            body_b->arcHeight = (fixedH >> 8) + 0x20;
            set_motion_offsets(body_b, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            start_action_5(body_b);
        }
    }
}

/* Links the partner to hero B: a partner already on the ground joins at once
   (hero_a_join_partner_next). Spawns effect 0x5DF at hero B, gives it action 4, starts an
   8-frame progress and moves on to hero_b_follow_partner. */
void link_partner_and_hero_b(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    partner->paramA8 = 1;
    if (partner->baseZ == 0)
    {
        if (HERO_MODE_ACTIVE(partner->mode))
        {
            partner->state = (void (*)(struct Actor *))hero_a_join_partner_next;
        }
    }
    effect_spawn_at(0x5DF, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 4, 0x2062, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    body_b->drawGroup = 0;
    body_b->drawDepth = 0;
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->motionStart = HERO_RATE_FRAMES(8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0; /* HERO_FLAG_PROGRESS_DONE */
    }
    body->state = (void (*)(struct Actor *))hero_b_follow_partner;
}

/* Hero B follows the partner: the partner may join when it is low enough, hero B is placed on the
   partner's target and takes its pose, hero A gets its jitter, then the timer decides the next state. */
void hero_b_follow_partner(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    s16 count;
    s32 jitterX;
    s32 jitterY;
    s32 limit;

    state_stack_advance_progress(body_b);
    if ((u32)partner->paramA8 != 0)
    {
        if ((partner->baseZ << 6) < body_b->ofsZ * body_b->progress)
        {
            if (HERO_MODE_ACTIVE(partner->mode))
                partner->state = (void (*)(struct Actor *))hero_a_join_partner_next;
        }
    }
    if ((body_b->flags & 0x20) == 0)
        return;
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        place_targets(body_b, partner->baseX / 0x100 + partner->ofsX, partner->baseY / 0x100 + partner->ofsY, 0, -1);
        body_b->arcHeight = 0x20;
        set_motion_offsets(body_b, 0x600);
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 6, 0x2025, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    count = HERO_WORK(body_a)->timing & 0xFFF;
    if ((u16)count <= 2)
    {
        body_a->dy = gHandOverJitterStart[count][0];
        body_a->dh = gHandOverJitterStart[HERO_WORK(body_a)->timing & 0xFFF][1];
    }
    else
    {
        const s8 *range = gHandOverDriftRange;

        if (range[0] < range[2])
            jitterX = range[0] + rand_below(range[2] - range[0], mt19937_next());
        else
            jitterX = range[2] + rand_below(range[0] - range[2], mt19937_next());
        body_a->dy = jitterX;
        if (range[1] < range[3])
            jitterY = range[1] + rand_below(range[3] - range[1], mt19937_next());
        else
            jitterY = range[3] + rand_below(range[1] - range[3], mt19937_next());
        body_a->dh = jitterY;
    }
    HERO_WORK(body_a)->timing++;
    limit = gHandOverLimitTable[gWorld->flags2BF.byte >> 6];
    if (limit != 0 && limit <= (HERO_WORK(body_a)->timing & 0xFFF))
    {
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = (void (*)(struct Actor *))hero_b_active_place_and_finish;
    }
    else
        body->state = (void (*)(struct Actor *))hero_b_step_and_release;
}

/* Steps hero B's motion. Once its step and progress reach wideHi / wideLo (14-bit fixed point), the
   partner link is released and hero B takes its pose; while still linked, the partner moves on as
   soon as it is above hero B. A or B skips to the active place. When hero B's motion ends, hero A
   gets its step rate and the pair goes on to the timer step. */
void hero_b_step_and_release(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    u32 wide_lo;
    u32 wide_hi;
    u32 *link;
    s32 reached;
    s32 release_step;
    s32 top_z;
    s32 progress;

    step_motion(body_b);
    wide_lo = hero_b->body.dhStep;
    wide_hi = hero_b->body.ground;
    release_step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(wide_hi << 14, wide_lo);
    if (HERO_WORK(&hero_b->body)->step > release_step)
        reached = FALSE;
    else
    {
        progress = hero_b->body.progress;
        reached = TRUE;
        if (progress < release_step)
            reached = FALSE;
    }
    link = &partner->paramA8;
    if (reached != FALSE)
    {
        if (*link != 0)
        {
            *link = 0;
            body_set_pose(6, body_b, 0x2E, 8);
            ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
    }
    if (*link != 0)
    {
        top_z = body_b->posZ + body_b->ofsZ;
        if (partner->baseZ < top_z)
        {
            if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
                partner->state = (void (*)(struct Actor *))hero_a_join_partner_next;
        }
    }
    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            body->state = (void (*)(struct Actor *))hero_b_active_place_and_finish;
        set_slot_value(0xD0, -1);
    }
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
            body_b->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xC);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        HERO_WORK(body_a)->timing &= 0xFFF;
        body->state = (void (*)(struct Actor *))hero_pair_timer_step_06f0;
    }
}

/* Hero pair timer step: frame and layer values at the marks of hero A's step, hero A's pose on the
   A key, the timer phase, then the next states of both heroes. */
void hero_pair_timer_step_06f0(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    s32 markA;
    s32 markA2;
    s32 markB;
    s32 rate;
    s32 lower;
    void (*fn)(struct Actor *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    markA = 0x4000;
    markB = 0x4000;
    state_stack_advance_progress(heroA);
    rate = (s16)heroA->motionStart;
    lower = markA - rate * 12;
    markA += rate * heroA->dy;
    markA2 = markA;
    markB += rate * heroA->dh;

    if (heroA->progress < markB)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((HERO_WORK(heroA)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lower))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_25(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, markA, markB))
    {
        set_body_part((struct SpriteObj *)heroA, 1, -0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(1, heroA, -0x2A, 0);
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

    if (step_reached(heroA, markB))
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

    if (heroA->progress > markB)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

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
    body_set_pose(6, heroA, -0x2A, 0);

after_zero:
    {
        s32 tmode = HERO_WORK(heroA)->timing >> 12;
        if (tmode != 0 && step_in_window(heroA, markA2, markB) && tmode > 1)
        {
            HERO_WORK(heroA)->timing &= 0xFFF;
            fn = hero_a_effect_link_rate_next;
            body->state = (void (*)(struct Actor *))fn;
            fn(body);
            return;
        }
    }

    if (step_reached(heroA, markA))
    {
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 1, 0x2025, 0);
            heroA->sprite->flags.bits.mode = 0;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    partner->paramA8 = 0;
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0xF, 0x2062, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
        heroB->state = (void (*)(struct Actor *))hero_b_start_anim_f;
    body = heroA;
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0x2024, 0);
        body->sprite->flags.bits.mode = 1;
    }
    body->state = (void (*)(struct Actor *))hero_a_visible_place_finish;
}


/* Once hero A's sprite is visible, walks hero A back to its home spot (its data's target, in 1/256
   pixels), gives it its idle action facing along its span, and clears its state to enter the finish
   rebuild. */
void hero_a_visible_place_finish(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 x;
    s32 y;
    s32 h;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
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
    }
}

/* Steps hero B's motion. When it ends, the partner link is released and each hero in turn walks back
   to its home spot (its data's target, in 1/256 pixels), takes its idle action facing along its span,
   and clears its state to enter the finish rebuild. */
void hero_b_active_place_and_finish(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    struct ActorPart *data;
    struct Sprite *sprite;
    struct HeroSpan *span;
    s32 x;
    s32 y;
    s32 h;

    step_motion(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        partner->paramA8 = 0;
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
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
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
    }
}

/* If hero B is active, starts its animation 0xF and holds the last frame; then the body moves on to
 * hero_b_shift_place_pose_next. */
void hero_b_start_anim_f(struct Actor *body)
{
    struct Actor *hero_b = &gWorld->slots[HERO_SLOT_B]->body;

    if (HERO_MODE_ACTIVE(hero_b->mode))
    {
        sprite_set_action((struct SpriteObj *)hero_b, 0xF, 0x2062, 0);
        hero_b->sprite->flags.bits.mode = 1;
    }
    body->state = (void (*)(struct Actor *))hero_b_shift_place_pose_next;
}

/* One step of a hero's end-of-action state: steps its motion, and once its flags bit 5 is set the
 * body clears its own state and hands its partner over to owner_take_link_state. */
void step_end_and_partner_next(struct Actor *body)
{
    struct Actor *partner = body->owner;

    step_motion(body);
    if ((body->flags & 0x20) != 0)
    {
        body->state = 0;
        partner->state = (void (*)(struct Actor *))owner_take_link_state;
    }
}

/* Waits for hero B's current animation to finish. Then, if hero B is in mode 2 or 4 (active),
 * it takes sprite action 0xE with image 0x2062 and drops out of its sprite mode, and this
 * hero moves on to hero_b_place_last_pose. */
void hero_b_wait_visible_anim_e(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xE, 0x2062, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_place_last_pose;
    }
}

/* Hero B's closing effect: sets slot 0x2E to -1, spawns effect 0x1E at hero B's position in whole
 * pixels, and clears its state so the body has no further step. */
void hero_b_fx_and_end(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    s32 px;
    s32 py;
    s32 pz;

    set_slot_value(0x2E, -1);
    px = body_b->posX;
    if (px < 0)
        px += 0xFF;
    px = px >> 8;
    py = body_b->posY;
    if (py < 0)
        py += 0xFF;
    py = py >> 8;
    pz = body_b->posZ;
    if (pz < 0)
        pz += 0xFF;
    pz = pz >> 8;
    effect_spawn_at(0x1E, px, py, pz, body_b);
    body_b->state = 0;
}

/* Waits for hero A's sprite to become visible (flag 8). Then, if hero A is in mode 2 or 4,
 * plays action 6 and clears the sprite's mode, and hands the body on to
 * hero_pair_place_finish_a_sprite. */
void hero_a_wait_visible_anim_33(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 6, 0x2033, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_pair_place_finish_a_sprite;
    }
}

/* Sets slot 0x38 to -1 through set_slot_value. While hero B is in an active mode, plays action 0xC
 * (animation 0x2062) with sprite mode 1. Then clears hero B's unk74/unk75 offsets and moves
 * this body on to hero_b_sprite_place_mirror. */
void hero_b_anim_c_then_clear(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    set_slot_value(0x38, -1);
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 0xC, 0x2062, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    body_b->drawGroup = 0;
    body_b->drawDepth = 0;
    body->state = (void (*)(struct Actor *))hero_b_sprite_place_mirror;
}

/* Waits until hero A's sprite is visible (flag 8). If hero A's mode is 2 or 4 (mode & 6), it plays action 4 with
   animation 0x2024 and holds the sprite on its last frame. Then the body moves on to hero_a_sprite_place_partner. */
void hero_a_wait_visible_anim_24(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 4, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_sprite_place_partner;
    }
}

/* Hero B's active effect: steps its motion and, once flag 0x20 is set (motion finished), sets slot 0x2E
 * to -1, spawns effect 0x1E at its position in whole pixels, and moves this body on to
 * hero_pair_place_finish_b_sprite. */
void hero_b_active_fx(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    s32 px;
    s32 py;
    s32 pz;

    step_motion(body_b);
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        px = body_b->posX;
        if (px < 0)
            px += 0xFF;
        px = px >> 8;
        py = body_b->posY;
        if (py < 0)
            py += 0xFF;
        py = py >> 8;
        pz = body_b->posZ;
        if (pz < 0)
            pz += 0xFF;
        pz = pz >> 8;
        effect_spawn_at(0x1E, px, py, pz, body_b);
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_pair_place_finish_b_sprite;
    }
}
extern u8 *gParty;



/* Advances hero A's progress; once its motion-done flag (0x20) is set, sets slot 0xAF to -1, starts
   action 0x2024 when hero A is in move mode 2 or 4 (and sets the sprite's mode to 1), then hands the
   state over to hero_a_rate_anim. */
void hero_a_active_anim_24(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_a_rate_anim;
    }
}

/* Runs hero A's motion. Once it has ended (flags 0x20), a hero A whose mode is 2 or 4 gets the standing
 * action 0 back, unflipped and in mode 0, and the body goes on to hero_a_rate_wait. */
void hero_a_active_anim_none(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *body_a;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    step_motion(body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_rate_wait;
    }
}

/* Waits until the body's linked next state (unkA8) is set, the state a partner was handed over with.
 * If there is none, clears the body's flag bit1 in the data and stops the body when its unkF6 is 0;
 * otherwise the body moves on to that linked state. */
void owner_take_link_state(struct Actor *body)
{
    s32 link;

    link = body->paramA8;
    if (link == 0)
    {
        ((struct HeroFlag111Bits *)&body->part->unk111)->bit1 = 0;
        if (body->part->hp == 0)
            obj_stop(body);
        else
            body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))link;
    }
}

/* Sets up a hero pair like the other pair_* starters: the pose value comes from the party entry of
 * the pose index, both hero bodies (A and B) share the partner and animation and get their counters and
 * scale reset, then the state moves to hero_pair_place_finish_ab. Schedules the partner's pose task. */
u32 hero_pair_setup(struct Actor *body)
{
    struct ActorPart *data;
    struct ActorPart *hero_a;
    struct ActorPart *hero_b;
    struct Actor *hero_a_body;
    struct Actor *hero_b_body;
    struct Actor *partner;
    const u8 *anim;
    u8 **party;
    u8 *entry;
    s32 pose;

    party = &gParty;
    data = body->part;
    pose = data->slot;
    entry = *party - ((((pose << 4) - pose) << 2) + 0x3C);
    data->damageScale = *(u16 *)(entry + 0x2A);
    hero_a = gWorld->slots[HERO_SLOT_A];
    hero_a_body = &hero_a->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    hero_b_body = &hero_b->body;
    partner = body->owner;
    hero_b_body->owner = partner;
    hero_a_body->owner = partner;
    anim = body->anim;
    hero_b_body->anim = anim;
    hero_a_body->anim = anim;
    partner->savedState = 0;
    hero_b_body->savedState = 0;
    hero_a_body->savedState = 0;
    partner->motionSpeed = 0x100;
    hero_b_body->motionSpeed = 0x100;
    hero_a_body->motionSpeed = 0x100;
    body->state = (void (*)(struct Actor *))hero_pair_place_finish_ab;
    hero_b_body->count = 0;
    hero_a_body->count = 0;
    schedule_pose_task(partner);
    return 1;
}

/* Ends a paired move: sets world state 5 and its mode bits from two party flags, then puts each
 * hero still in body mode 2 or 4 back beside its data's target point (A at +8,+16, B at -10,-16),
 * starts its stand animation (0x2034 for A, 0x2063 for B) and finishes A's move, before handing
 * body over to hero_b_step_active_to_176c. */
void hero_pair_place_finish_ab(struct Actor *body)
{
    struct ActorPart *heroA;
    struct ActorPart *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct ActorPart *data;
    s32 none;
    s32 x;
    s32 y;
    s32 z;

    gWorld->unk0E = 5;
    /* world mode bits 6-7 from a party flag bit at 0x46 and one at 0x48 */
    gWorld->mode.bits.hi2 =
        (((struct PartyByteA *)&gParty[0x46])->high6 & 1)
        + ((((u32)*(u16 *)(gParty + 0x48) << 22) >> 26) & 1) * 2;
    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    none = -1;
    set_slot_value(0x88, none);
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        data = bodyA->part;
        x = data->targetX / 0x100 + 8;
        y = data->targetY / 0x100 + 0x10;
        z = data->targetH / 0x100;
        place_targets(bodyA, x, y, z, none);
        set_motion_start(bodyA, 0x200);
    }
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2034, 0);
        bodyA->sprite->flags.bits.mode = 0;
    }
    if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
    {
        bodyA->state = 0;
        enter_finish_flag(bodyA);
    }
    if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
    {
        data = bodyB->part;
        x = data->targetX / 0x100 - 0xA;
        y = data->targetY / 0x100 - 0x10;
        z = data->targetH / 0x100;
        place_targets(bodyB, x, y, z, -1);
        set_motion_start(bodyB, 0x200);
    }
    if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2063, 0);
        bodyB->sprite->flags.bits.mode = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_step_active_to_176c;
}
