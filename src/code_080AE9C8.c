#include "hero.h"
#include "structs.h"
#include "ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_regroup.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.flags bit step_motion sets when the body has reached its motion target. */
#define HERO_FLAG_MOTION_DONE 0x20



extern u8 gSys[];

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

/* Step length within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->step <= x)
    {
        t = a->progress;
        r = 1;
        if (t >= x)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Progress at least lo and step length within hi (both clamped, lo at most hi). */
static inline u32 step_in_window(struct HeroBody *a, s32 lo, s32 hi)
{
    u32 r;
    s32 t;

    if (lo < 0)
        lo = 0;
    if (hi < 0)
        hi = 0;
    if (lo > 0x4000)
        lo = 0x4000;
    if (hi > 0x7FFF)
        hi = 0x7FFF;
    if (hi < lo)
        lo = hi;
    if (a->progress >= lo)
    {
        t = a->step;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Softer frame values (0x66) for the three body chains, layer 6 for every listed sprite. */
static inline void frames_soft(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->child;
    }
    p = (struct HeroBody *)(struct HeroSpriteLink *)gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 6;
        p = p->next;
    }
}

/* Full frame values for the three body chains, layer 0x10 for every listed sprite. */
static inline void frames_full(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->child;
    }
    p = (struct HeroBody *)(struct HeroSpriteLink *)gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->next;
    }
}

static inline void world_mode_set_bit5(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2_or_more(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~2) != 0;
}

/* Waits for hero A's current animation to finish, then starts the pair action: hero A's child
 * goes to action 2, hero A takes pose 5, hero B is placed 10 px right of and 6 px above hero A's
 * target, sound 0xA7 plays and hero B starts approaching its partner. */
void pair_action_b_follow_a(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (body_a->child != NULL && body_a->child->sprite->unk21 != 2)
            sprite_set_action((struct SpriteObj *)body_a->child, 2, 0, 0);
        body_b->unk75 = body_a->unk75;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2032, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body_b->targetX = body_b->posX = body_a->targetX + 0xA00;
        body_b->targetY = body_b->posY = body_a->targetY;
        body_b->targetZ = body_b->posZ = body_a->targetZ + 0x600;
        set_slot_value(0xA7, -1);
        body->state = pair_action_approach;
    }
}

/* Hero B walks toward its partner: while it is more than 45 px away, it aims 30 px closer and
 * settles; once close enough it aims at the partner itself and the pair action ends. */
void pair_action_approach(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 stepX;
    s32 stepY;
    s32 x;
    s32 y;

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 0xC, 0x2061, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    /* distances in 1/16 px */
    dx = (partner->posX - body_b->posX) / 0x10;
    dy = (partner->posY - body_b->posY) / 0x10;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy);
    if (dist > 0x2D0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            stepX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * 30, dist);
            stepY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * 30, dist);
            x = body_b->targetX / 0x100 + body_b->ofsX + stepX;
            y = body_b->targetY / 0x100 + body_b->ofsY + stepY;
            place_targets((struct Actor *)body_b, x, y, 0, -1);
            {
                u16 height = 0x28;
                body_b->height = height;
            }
            set_motion_offsets((struct Actor *)body_b, 0x600);
        }
    }
    else
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, partner->targetX / 0x100 + partner->ofsX,
                partner->targetY / 0x100 + partner->ofsY, 0, -1);
            {
                u16 height = 0x28;
                body_b->height = height;
            }
            set_motion_offsets((struct Actor *)body_b, 0x600);
        }
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = hero_b_motion_end_edac;
        return;
    }
    body->state = pair_action_settle;
}

/* One hop of hero B toward its partner: moves it along its jump, switches to the falling pose
   (action 0xB) on the frame it passes the top of the arc (step (unk98 << 14) / unk94), and to the
   landing pose (0xA) once it falls below height 0x2600. When it lands it plays sound 0x30 and
   effect 0x2FF9 there, and hands back to pair_action_approach for the next hop. */
void pair_action_settle(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_b = world->heroB;
    struct HeroBody *body_b = &hero_b->body;
    u32 at_peak;
    register s32 peak_step asm("r2");
    s32 mx;
    s32 my;
    s32 progress;

    step_motion((struct Actor *)body_b);
    mx = (s32)body_b->arcSpeed;
    my = (s32)body_b->unk98;
    peak_step = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(my << 14, mx);
    if (body_b->step <= peak_step)
    {
        progress = body_b->progress;
        at_peak = 1;
        if (progress >= peak_step)
            goto done;
    }
    at_peak = 0;
done:
    if (at_peak)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
    }
    if (body_b->sprite->unk21 == 0xB && body_b->posZ <= 0x25FF)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xA, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
    }
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x30, -1);
        effect_spawn_at(0x2FF9, body_b->posX / 0x100, body_b->posY / 0x100,
            body_b->posZ / 0x100, (struct ActorObj *)body_b);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = pair_action_approach;
    }
}

/* Called when hero B's motion ends: re-targets the motion and sprite of both heroes, releases the contact,
 * and sends both heroes back to the finish-rebuild state. */
void hero_b_motion_end_edac(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct Hero *hero_b = world->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    struct HeroData *motion;
    register s32 ratio asm("r2");
    u32 in_range;
    s32 span_x;
    s32 span_y;
    s32 progress;
    s32 linked;
    s32 px;
    s32 py;
    s32 pz;
    s16 *span_p;

    step_motion((struct Actor *)body_b);
    span_x = (s32)body_b->arcSpeed;
    span_y = (s32)body_b->unk98;
    ratio = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(span_y << 14, span_x);
    if (body_b->step <= ratio)
    {
        progress = body_b->progress;
        in_range = 1;
        if (progress >= ratio)
            goto done;
    }
    in_range = 0;
done:
    if (in_range)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xB, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
    }
    if (body_b->sprite->unk21 == 0xB && body_b->posZ <= 0x25FF)
    {
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0xA, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
    }
    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x55, -1);
    obj_release((struct PoolObj *)body_a->child);
    ((struct CcBits *)&body_b->cc)->lo7 = 0;
    body_b->scale = 0x100;
    linked = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040211A8);
    body_b->count++;
    if (linked == 1)
    {
        obj_slot_update((struct Actor *)body_b);
        return;
    }
    if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
    {
        px = partner->targetX / 0x100 + partner->ofsX;
        py = partner->targetY / 0x100 + partner->ofsY;
        pz = partner->targetZ / 0x100 + partner->ofsZ;
        effect_spawn_at(0x6E3, px, py, pz, (struct ActorObj *)partner);
    }
    set_slot_value(0x53, -1);
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        motion = body_b->data;
        place_targets((struct Actor *)body_b, motion->targetX / 0x100, motion->targetY / 0x100,
            motion->targetH / 0x100, -1);
        set_motion_start((struct Actor *)body_b, 0x400);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        ((struct SpriteMirrorByte *)&body_b->sprite->mirror)->mirror =
            (span_p = &body_b->span.a)[0] >= span_p[1];
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        body_b->state = 0;
        enter_finish_rebuild((struct Actor *)body_b);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        motion = body_a->data;
        place_targets((struct Actor *)body_a, motion->targetX / 0x100, motion->targetY / 0x100,
            motion->targetH / 0x100, -1);
        set_motion_start((struct Actor *)body_a, 0x400);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        ((struct SpriteMirrorByte *)&body_a->sprite->mirror)->mirror =
            (span_p = &body_a->span.a)[0] >= span_p[1];
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = 0;
        enter_finish_rebuild((struct Actor *)body_a);
    }
}

/* Waits for hero A's sprite to finish (flags bit 3). Then plays slot 0xA7, gives A's child action 3,
 * puts hero B 10 px beside and 6 px above hero A (positions are 24.8), and walks it at speed 0x380
 * to 24 px left of / 12 px below the partner; the next state is hero_b_walk_to_partner_then_pair_af2bc. */
void pair_action_b_follow_partner(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;

    if ((body_a->sprite->flags & 8) != 0)
    {
        set_slot_value(0xA7, -1);
        if (body_a->child->sprite->unk21 != 3)
            sprite_set_action((struct SpriteObj *)body_a->child, 3, 0, 0);
        body_b->unk75 = body_a->unk75;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2032, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body_b->targetX = body_b->posX = body_a->targetX + 0xA00;
        body_b->targetY = body_b->posY = body_a->targetY;
        body_b->targetZ = body_b->posZ = body_a->targetZ + 0x600;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, partner->targetX / 0x100 + partner->ofsX - 0x18,
                partner->targetY / 0x100 + partner->ofsY,
                partner->targetZ / 0x100 + partner->ofsZ - 0xC, -1);
            set_motion_start((struct Actor *)body_b, 0x380);
        }
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_b_walk_to_partner_then_pair_af2bc;
    }
}

/* Hero B walks toward its partner, then pairs with it: the mirror of hero_a_walk_to_partner_then_pair.
 * Each frame it steps B and draws both heroes; a key press in the window (keys & 2) sets B's timer
 * phase (1 = reached the end, 2 = key pressed). Phase 2 makes B join its partner (a partner-linked
 * flag, contact action 0x040313A8 and effect 0x2E10) and moves on to hero_b_steps. Once B is grounded
 * (flags bit 0x20) it takes the other contact action (0x040212A8, effect 0x6E3) and moves on to
 * hero_b_set_take_target_state. */
void hero_b_walk_to_partner_then_pair_af2bc(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct Hero *hero_b;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 end;
    s32 full_progress;
    s32 rate;
    s32 lead_step_10;
    s32 lead_step_8;
    s32 spawn_x;
    s32 spawn_y;
    s32 spawn_z;

    body_a = &gWorld->heroA->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    partner = body->partner;
    end = 0x4000;
    full_progress = 0x4000;
    step_motion((struct Actor *)body_b);
    rate = (s16)hero_b->body.handle;
    lead_step_10 = end - (((rate << 2) + rate) << 1);
    lead_step_8 = end - (rate << 3);

    if (body_b->progress < end)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, lead_step_10))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_soft(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, lead_step_8, end))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((((struct HeroKeys3E *)gSys)->keys & 2) != 0)
        {
            body_set_pose(2, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(body_a, body_b, partner);
                else
                    frames_full(body_a, body_b, partner);
                display_flush();
            }
            body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, end))
    {
        world_mode_set_bit5();
        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_b->progress > end)
        goto after_zero;

    if ((((struct HeroKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timer_mode = body_b->unkAE >> 12;

        if (timer_mode != 0 && step_in_window(body_b, full_progress, end) && timer_mode == 2)
        {
            obj_release((struct PoolObj *)body_a->child);
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action((struct SpriteObj *)body_b, 0xD, 0x2061, 0);
                ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
            }
            ((struct HeroDataFlagBits *)&partner->data->flags111)->partnerLinked = 1;
            ((struct CcBits *)&body_b->cc)->lo7 = 0;
            body_b->scale = 0x100;
            resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040313A8);
            body_b->count++;
            if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
            {
                spawn_x = partner->targetX / 0x100 + partner->ofsX;
                spawn_y = partner->targetY / 0x100 + partner->ofsY;
                spawn_z = partner->targetZ / 0x100;
                spawn_z += partner->ofsZ;
                effect_spawn_at(0x2E10, spawn_x, spawn_y, spawn_z, (struct ActorObj *)partner);
            }
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = hero_b_steps;
            return;
        }
    }

    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x63, -1);
    obj_release((struct PoolObj *)body_a->child);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 6, 0x2061, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    {
        s32 link_result;

        ((struct CcBits *)&body_b->cc)->lo7 = 0;
        body_b->scale = 0x100;
        link_result = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040212A8);
        body_b->count++;
        if (link_result == 1)
        {
            obj_slot_update((struct Actor *)body_b);
            return;
        }
    }
    if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
    {
        spawn_x = partner->targetX / 0x100 + partner->ofsX;
        spawn_y = partner->targetY / 0x100 + partner->ofsY;
        spawn_z = partner->targetZ / 0x100;
        spawn_z += partner->ofsZ;
        effect_spawn_at(0x6E3, spawn_x, spawn_y, spawn_z, (struct ActorObj *)partner);
    }
    if (HERO_MODE_ACTIVE(body->mode))
        body->state = hero_b_set_take_target_state;
}

/* Like pair_action_b_follow_partner, at speed 0x480: once hero A's animation is done, plays sound 0xA7,
 * gives A's child action 3, puts hero B 10 px beside and 6 px above hero A (positions are 24.8), and
 * walks it to 24 px left of / 12 px below the partner; the next state is hero_b_step_threshold_fc4c. */
void hero_b_to_partner_slow(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;

    if (body_a->sprite->flags & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0xA7, -1);
        if (body_a->child->sprite->unk21 != 3)
            sprite_set_action((struct SpriteObj *)body_a->child, 3, 0, 0);
        body_b->unk75 = body_a->unk75;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2032, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2061, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body_b->targetX = body_b->posX = body_a->targetX + (10 << 8);
        body_b->targetY = body_b->posY = body_a->targetY;
        body_b->targetZ = body_b->posZ = body_a->targetZ + (6 << 8);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, partner->targetX / 0x100 + partner->ofsX - 24,
                partner->targetY / 0x100 + partner->ofsY,
                partner->targetZ / 0x100 + partner->ofsZ - 12, -1);
            set_motion_start((struct Actor *)body_b, 0x480);
        }
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_b_step_threshold_fc4c;
    }
}

/* Hero B steps toward its partner: its progress advances, and inside the window the B key sets the top
   nibble of its timer (a pending command, low 12 bits kept). A pending command of 2 releases its child
   and links it to the partner, with a spark effect when the partner's flags allow it, then hero B moves
   on to hero_b_steps. Once its step flag (0x20) is set, the link is made the same way and hero B goes
   to hero_b_set_take_target_state. */
void hero_b_step_threshold_fc4c(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct Hero *hero_b;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_mid;
    s32 rate;
    s32 lead_step;
    s32 window_lo;
    s32 link_result;
    s32 spawn_x;
    s32 spawn_y;
    s32 spawn_z;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    partner = body->partner;
    step_end = 0x4000;
    step_mid = 0x4000;
    step_motion((struct Actor *)body_b);
    rate = (s16)hero_b->body.handle;
    lead_step = step_end - (((rate << 2) + rate) << 1);
    window_lo = step_end - (rate << 3);

    if (body_b->progress < step_end)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, lead_step))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_soft(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, window_lo, step_end))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((((struct HeroKeys3E *)gSys)->keys & 2) != 0)
        {
            body_set_pose(2, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(body_a, body_b, partner);
                else
                    frames_full(body_a, body_b, partner);
                display_flush();
            }
            body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_b, step_end))
    {
        world_mode_set_bit5();
        body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_b->progress > step_end)
        goto after_zero;

    if ((((struct HeroKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    body_b->unkAE = (body_b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timer_mode = body_b->unkAE >> 12;

        if (timer_mode != 0 && step_in_window(body_b, step_mid, step_end) && timer_mode == 2)
        {
            obj_release((struct PoolObj *)body_a->child);
            if (HERO_MODE_ACTIVE(body_b->mode))
            {
                sprite_set_action((struct SpriteObj *)body_b, 0xD, 0x2061, 0);
                ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
            }
            ((struct HeroDataFlagBits *)&partner->data->flags111)->partnerLinked = 1;
            ((struct CcBits *)&body_b->cc)->lo7 = 0;
            body_b->scale = 0x100;
            resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040315A8);
            body_b->count++;
            if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
            {
                spawn_x = partner->targetX / 0x100 + partner->ofsX;
                spawn_y = partner->targetY / 0x100 + partner->ofsY;
                spawn_z = partner->targetZ / 0x100;
                spawn_z += partner->ofsZ;
                effect_spawn_at(0x2E29, spawn_x, spawn_y, spawn_z, (struct ActorObj *)partner);
            }
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = hero_b_steps;
            return;
        }
    }

    if ((body_b->flags & 0x20) == 0)
        return;
    set_slot_value(0x63, -1);
    obj_release((struct PoolObj *)body_a->child);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 6, 0x2061, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    ((struct CcBits *)&body_b->cc)->lo7 = 0;
    body_b->scale = 0x100;
    link_result = resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, 0x040214A8);
    body_b->count++;
    if (link_result == 1)
    {
        obj_slot_update((struct Actor *)body_b);
        return;
    }
    if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
    {
        spawn_x = partner->targetX / 0x100 + partner->ofsX;
        spawn_y = partner->targetY / 0x100 + partner->ofsY;
        spawn_z = partner->targetZ / 0x100;
        spawn_z += partner->ofsZ;
        effect_spawn_at(0x6F7, spawn_x, spawn_y, spawn_z, (struct ActorObj *)partner);
    }
    if (HERO_MODE_ACTIVE(body->mode))
        body->state = hero_b_set_take_target_state;
}
