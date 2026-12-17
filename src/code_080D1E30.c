#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_entry.h"
#include "struct/actor_part.h"
#include "struct/cc_bits.h"
#include "struct/sprite_mirror_byte.h"
#include "struct/world.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "struct/sys.h"
#include "hero/world_mode.h"
#include "struct/actor.h"

extern struct Sys gSys;

struct DataConnectBits
{
    u8 lo1 : 1;
    u8 connect : 1;
    u8 hi : 6;
};

struct ActiveBit
{
    u8 lo5 : 5;
    u8 active : 1;
    u8 hi : 2;
};

struct Hero
{
    u8 filler0[8];
    struct Actor body;
};

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* Sprite flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

/* Body flags bit set by step_motion / state_stack_advance_progress once the motion has finished. */
#define BODY_FLAG_MOTION_DONE 0x20

extern struct World *gWorld;


/* Hero A jumps onto hero B's head: plays sound 0x2B (set_slot_value queues a sound
 * id/volume), sets A's jump animation, aims its motion at B's target position (0x14 below
 * the offset top) with an arc as high as B plus a little, then continues with
 * hero_a_place_at_child_target, which squashes B as A lands. */
void hero_a_place_at_b_target(struct Actor *body)
{
    struct Hero *heroA = gWorld->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;
    struct Actor *bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    s32 height;

    set_slot_value(0x2B, -1);
    if (HERO_MODE_ACTIVE(heroA->body.mode))
    {
        if (bodyA->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)bodyA, 5, 0x2000, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)bodyA, 5, 0x204D, 0);
        }
        ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyA->sprite)->flags)->mode = 1;
    }
    ((struct SpriteMirrorByte *)&((struct SpriteEntry *)bodyA->sprite)->unk11)->mirror = 1;
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        place_targets(bodyA, bodyB->baseX / 0x100 + bodyB->ofsX, bodyB->baseY / 0x100 + bodyB->ofsY,
                      bodyB->baseZ / 0x100 + bodyB->ofsZ - 0x14, -1);
        /* B's height: its own Z offset, or the current animation frame's. */
        if (bodyB == (struct Actor *)((u8 *)bodyB->part + 8))
        {
            height = bodyB->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)bodyB, 0);
            height = bodyB->unk47;
        }
        height += bodyB->baseZ / 0x100;
        height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(4, height * height / 0x40 + 2);
        bodyA->arcHeight = height;
        set_motion_offsets(bodyA, 0x500);
    }
    body->state = (void (*))(u32)hero_a_place_at_child_target;
}

/* Hero A falls onto hero B: while A is below its target height and inside B's top, B's sprite is squashed
 * by A's height. When A's motion ends (flag 0x20) it plays sound 0x2B, unmirrors, aims a small arc at its
 * child's target (0x14 left of it), sets action 0x2036 and goes on to hero_a_step_window_20e8. */
void hero_a_place_at_child_target(struct Actor *body)
{
    struct Hero *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    s32 squashHeight;
    s32 zA;
    s32 x;
    s32 y;
    s32 z;
    s32 targetZ;
    s32 t;

    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    step_motion(bodyA);
    squashHeight = (s8)heroB->body.ofsZ - 4;
    zA = bodyA->posZ;
    if (zA < bodyA->baseZ)
    {
        if (zA < bodyB->posZ + (squashHeight << 8))
        {
            ((struct SpriteEntry *)bodyB->sprite)->unk6 = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(zA, squashHeight);
        }
    }
    if (bodyA->flags & 0x20)
    {
        set_slot_value(0x2B, -1);
        ((struct SpriteMirrorByte *)&((struct SpriteEntry *)bodyA->sprite)->unk11)->mirror = 0;
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            t = (bodyA->child)->baseX;
            if (t < 0)
                t += 0xff;
            x = (t >> 8) + (bodyA->child)->ofsX - 0x14;
            t = (bodyA->child)->baseY;
            if (t < 0)
                t += 0xff;
            y = (t >> 8) + (bodyA->child)->ofsY;
            targetZ = (bodyA->child)->baseZ;
            if (targetZ < 0)
                targetZ += 0xff;
            z = targetZ >> 8;
            place_targets(bodyA, x, y, z, -1);
            t = (bodyA->child)->baseZ;
            if (t < 0)
                t += 0xff;
            bodyA->arcHeight = (t >> 8) + 2;
            set_motion_offsets(bodyA, 0x500);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            sprite_set_action((struct SpriteObj *)bodyA, 7, 0x2036, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)bodyA->sprite)->flags)->mode = 1;
        }
        bodyA->dx &= 0xFFF;
        body->state = (void (*))(u32)hero_a_step_window_20e8;
    }
}

/* Previous progress within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if ((s16)a->timer <= x)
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

/* Progress at least lo and previous progress within hi (both clamped, lo at most hi). */
static inline u32 step_in_window(struct Actor *a, s32 lo, s32 hi)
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
        t = (s16)a->timer;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Slow speed for the three body chains, layer 6 for every listed sprite. */
static inline void speeds_slow(struct Actor *a, struct Actor *b, struct Actor *partner)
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
        if ((struct SpriteEntry *)p->sprite != 0)
            ((struct SpriteEntry *)p->sprite)->frame = 6;
        p = p->next;
    }
}

/* Normal speed for the three body chains, layer 0x10 for every listed sprite. */
static inline void speeds_normal(struct Actor *a, struct Actor *b, struct Actor *partner)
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
        if ((struct SpriteEntry *)p->sprite != 0)
            ((struct SpriteEntry *)p->sprite)->frame = 0x10;
        p = p->next;
    }
}

/* Hero A steps through the timing window: hero B's sprite grows to full size, speeds and layers
   change at the window marks, the A key in the window sets a pose, then the next state. */
void hero_a_step_window_20e8(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    struct Actor *child;
    s32 full;
    s32 rate;
    s32 start;
    s32 end;
    u32 m;
    void (*fn)(struct Actor *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_motion(heroA);

    if ((s16)((struct SpriteEntry *)heroB->sprite)->unk6 <= 0xFF)
    {
        ((struct SpriteEntry *)heroB->sprite)->unk6 = ((struct SpriteEntry *)heroB->sprite)->unk6 + 0x10;
        if ((s16)((struct SpriteEntry *)heroB->sprite)->unk6 > 0x100)
            ((struct SpriteEntry *)heroB->sprite)->unk6 = 0x100;
    }

    rate = (s16)heroA->motionStart;
    start = -(rate << 2) + 0x4000;
    full = 0x4000;
    end = full + (rate << 3);

    if (heroA->progress < end)
        ((struct ActiveBit *)&heroA->flags)->active = 0;

    if (heroA->dx >> 12 != 0)
        goto after_zero;

    if (step_reached(heroA, start))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            speeds_slow(heroA, heroB, partner);
        else
            speeds_normal(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, full, end))
    {
        set_body_part((struct SpriteObj *)heroA, 1, 0x20, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, heroA, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    speeds_normal(heroA, heroB, partner);
                else
                    speeds_normal(heroA, heroB, partner);
                display_flush();
            }
            heroA->dx = ((u16)heroA->dx & 0xFFF) | 0x2000;
        }
    }

    if (heroA->dx >> 12 != 0)
        goto after_zero;

    if (step_reached(heroA, end))
    {
        world_mode_set_bit4();
        heroA->dx = ((u16)heroA->dx & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            speeds_normal(heroA, heroB, partner);
        else
            speeds_normal(heroA, heroB, partner);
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
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    heroA->dx = ((u16)heroA->dx & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        speeds_normal(heroA, heroB, partner);
    else
        speeds_normal(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, 0x2E, 0);

after_zero:
    {
        s32 tmode = (u16)heroA->dx >> 12;
        if (tmode != 0 && step_in_window(heroA, full, end) && tmode > 1)
        {
            heroA->dx &= 0xFFF;
            fn = hero_a_child_next_state_anim;
            body->state = (void (*))(u32)fn;
            fn(body);
            return;
        }
    }

    if (step_reached(heroA, full))
    {
        m = heroA->mode & 6;
        if (m == 2 || m == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 8, 0x2036, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 0;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    set_slot_value(0x88, -1);
    child = heroA->child;
    m = child->mode & 6;
    if (m == 2 || m == 4)
        child->state = (void (*))(u32)body_place_at_midpoint;
    m = heroA->mode & 6;
    if (m == 2 || m == 4)
    {
        sprite_set_action((struct SpriteObj *)heroA, 9, 0x2036, 0);
        ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 0;
    }
    body->state = (void (*))(u32)hero_a_place_own_target_anim11;
}

/* State handler: once hero A's current animation has finished, aim its motion back down to
 * its own target position on the ground (z 0) with speed 0 and acceleration 0x66, play
 * action 0xB, and continue with hero_a_step_scaled_fx, which steps that motion. */
void hero_a_place_own_target_anim11(struct Actor *body)
{
    struct Actor *heroBody;
    s32 x;
    s32 y;

    heroBody = &gWorld->slots[HERO_SLOT_A]->body;
    if (((struct SpriteEntry *)heroBody->sprite)->flags & SPRITE_FLAG_ANIM_DONE)
    {
        if (HERO_MODE_ACTIVE(heroBody->mode))
        {
            x = heroBody->baseX / 0x100 + heroBody->ofsX;
            y = heroBody->baseY / 0x100 + heroBody->ofsY;
            place_targets(heroBody, x, y, 0, -1);
            set_motion_speed_aux(heroBody, 0, 0x66);
        }
        if (HERO_MODE_ACTIVE(heroBody->mode))
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0xB, 0x2036, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
        body->state = (void (*))(u32)hero_a_step_scaled_fx;
    }
}

/* State handler: moves hero A on its accelerating fall back to its own target (set up by
 * hero_a_place_own_target_anim11); once it has landed it plays sound 0x2E, spawns landing dust
 * (effect 0x1E) where it stands, plays action 0xC (art 0x2036) if it is on the field and hands
 * over to hero_pair_place_both_rebuild. */
void hero_a_step_scaled_fx(struct Actor *body)
{
    struct Actor *heroA;
    s32 x;
    s32 y;
    s32 z;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    step_motion_scaled(heroA);
    if (heroA->flags & BODY_FLAG_MOTION_DONE)
    {
        set_slot_value(0x2E, -1);
        /* positions are 8.8 fixed point, rounded toward 0 */
        x = heroA->posX;
        if (x < 0)
            x += 0xff;
        x >>= 8;
        y = heroA->posY;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        z = heroA->posZ;
        if (z < 0)
            z += 0xff;
        z >>= 8;
        effect_spawn_at(0x1E, x, y, z, heroA);
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 0xC, 0x2036, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 0;
        }
        body->state = (void (*))(u32)hero_pair_place_both_rebuild;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, play sound 0x53
 * (set_slot_value queues the song) and send both heroes (B first, then A) walking
 * back to their home positions stored in their BodyData. Each hero on the field
 * gets the walk action (0x204F if it has a pose, else 0x2002), faces the way it
 * walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_both_rebuild(void)
{
    struct Actor *hero_a;
    struct Actor *hero_b;
    struct ActorPart *home;
    s16 *move_x;
    s32 t;
    s32 home_x;
    s32 home_y;
    s32 home_z;

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    if (((struct SpriteEntry *)hero_a->sprite)->flags & 8)
    {
        set_slot_value(0x53, -1);
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            home = hero_b->part;
            t = home->targetX;
            if (t < 0)
                t += 0xff;
            home_x = t >> 8;
            t = home->targetY;
            if (t < 0)
                t += 0xff;
            home_y = t >> 8;
            t = home->targetH;
            if (t < 0)
                t += 0xff;
            home_z = t >> 8;
            place_targets(hero_b, home_x, home_y, home_z, -1);
            set_motion_start(hero_b, 0x400);
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            if (hero_b->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_b, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_b, 0, 0x204F, 0);
            }
            /* face left when the walk goes towards smaller X */
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)hero_b->sprite)->unk11)->mirror = (move_x = &HERO_WORK(hero_b)->span.a)[0] >= move_x[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_b->sprite)->flags)->mode = 0;
        }
        if ((hero_b->mode & 6) == 2 || (hero_b->mode & 6) == 4)
        {
            hero_b->state = 0;
            enter_finish_rebuild(hero_b);
        }
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            home = hero_a->part;
            t = home->targetX;
            if (t < 0)
                t += 0xff;
            home_x = t >> 8;
            t = home->targetY;
            if (t < 0)
                t += 0xff;
            home_y = t >> 8;
            t = home->targetH;
            if (t < 0)
                t += 0xff;
            home_z = t >> 8;
            place_targets(hero_a, home_x, home_y, home_z, -1);
            set_motion_start(hero_a, 0x400);
        }
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            if (hero_a->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)hero_a, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)hero_a, 0, 0x204F, 0);
            }
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)hero_a->sprite)->unk11)->mirror = (move_x = &HERO_WORK(hero_a)->span.a)[0] >= move_x[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)hero_a->sprite)->flags)->mode = 0;
        }
        if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
        {
            hero_a->state = 0;
            enter_finish_rebuild(hero_a);
        }
    }
}

/* When the body is active, places it at the midpoint of its own and its partner's targets, sets its jump arc from the Z target, then moves to body_place_at_midpoint_arc. */
void body_place_at_midpoint(struct Actor *body)
{
    s32 midX;
    s32 midY;
    s32 sumX;
    s32 sumY;
    s32 sumZ;
    struct Actor *partner;

    partner = body->owner;
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        sumX = partner->baseX + body->baseX;
        if (sumX < 0)
            sumX += 0xff;
        midX = ((sumX >> 8) + partner->ofsX) / 2;
        sumY = partner->baseY + body->baseY;
        if (sumY < 0)
            sumY += 0xff;
        midY = ((sumY >> 8) + partner->ofsY) / 2;
        place_targets(body, midX, midY, 0, -1);
        sumZ = body->baseZ;
        if (sumZ < 0)
            sumZ += 0xff;
        body->arcHeight = (sumZ >> 8) + 2;
        set_motion_offsets(body, 0x300);
    }
    body->state = (void (*))(u32)body_place_at_midpoint_arc;
}

/* Second hop towards the partner: once the body's motion is done (sound 0x9C), it aims at the midpoint
 * between itself and the partner (x, y with the partner's offsets) with an arc over the partner's head:
 * the partner's height (its Z offset, or the current animation frame's) plus its target Z, plus
 * (0x50 - partner top)/2 squared over (that + height^2/64). Then body_link_partner_fx_slot55 hits it. */
void body_place_at_midpoint_arc(struct Actor *body)
{
    s32 height;
    struct Actor *partner;
    s32 sumX;
    s32 sumY;
    s32 partnerZ;
    s32 partnerTargetZ;
    s32 ofsZ;
    s32 midX;
    s32 midY;
    s32 clearance;

    partner = body->owner;
    step_motion(body);
    if (body->flags & BODY_FLAG_MOTION_DONE)
    {
        set_slot_value(0x9C, -1);
        if (HERO_MODE_ACTIVE(body->mode))
        {
            sumX = partner->baseX + body->baseX;
            if (sumX < 0)
                sumX += 0xff;
            midX = ((sumX >> 8) + partner->ofsX) / 2;
            sumY = partner->baseY + body->baseY;
            if (sumY < 0)
                sumY += 0xff;
            midY = ((sumY >> 8) + partner->ofsY) / 2;
            place_targets(body, midX, midY, 0, -1);
            partnerZ = partner->posZ;
            if (partnerZ < 0)
                partnerZ += 0xff;
            partnerZ >>= 8;
            ofsZ = partner->ofsZ;
            clearance = (0x50 - (partnerZ + ofsZ)) / 2;
            if (partner == (struct Actor *)((u8 *)partner->part + 8))
            {
                height = ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)partner, 0);
                height = partner->unk47;
            }
            partnerTargetZ = partner->baseZ;
            if (partnerTargetZ < 0)
                partnerTargetZ += 0xff;
            height += partnerTargetZ >> 8;
            height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(clearance * clearance, clearance + height * height / 0x40);
            body->arcHeight = height;
            set_motion_offsets(body, 0x500);
        }
        body->state = (void (*))(u32)body_link_partner_fx_slot55;
    }
}

/* Moves the body until its motion is done (flags 0x20), then hits its partner: releases
 * the partner's connect bit, plays sound 0x55 (set_slot_value queues a sound), resolves the
 * contact and counts the hit. If the partner is still showing damage, spawns a hit effect
 * at it (0x7D for sprite anims 3, 5, 7, 9 and 11, else effect 0); an active body then
 * finishes with body_finish_object. */
void body_link_partner_fx_slot55(struct Actor *body)
{
    struct Actor *target;
    s32 hitY;
    s32 hitX;

    target = body->owner;
    step_motion(body);
    if (body->flags & 0x20)
    {
        ((struct DataConnectBits *)&target->part->unk111)->connect = 0;
        set_slot_value(0x55, -1);
        ((struct CcBits *)&body->cc)->lo7 = 0x19;
        body->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)target, 0, 0, 0x0423448C);
        body->count++;
        if (target->part->hp > 0 || (target->part->unk111 & 2))
        {
            switch (((struct SpriteEntry *)body->sprite)->anim - 3)
            {
            case 0:
            case 2:
            case 4:
            case 6:
            case 8:
                hitX = target->baseX;
                if (hitX < 0)
                    hitX += 0xff;
                hitX >>= 8;
                hitX += target->ofsX;
                hitY = target->baseY;
                if (hitY < 0)
                    hitY += 0xff;
                hitY >>= 8;
                hitY += target->ofsY;
                effect_spawn_at(0x7D, hitX, hitY, 0, target);
                break;
            default:
                hitX = target->baseX;
                if (hitX < 0)
                    hitX += 0xff;
                hitX >>= 8;
                hitX += target->ofsX;
                hitY = target->baseY;
                if (hitY < 0)
                    hitY += 0xff;
                hitY >>= 8;
                hitY += target->ofsY;
                effect_spawn_at(0, hitX, hitY, 0, target);
                break;
            }
        }
        if (HERO_MODE_ACTIVE(body->mode))
        {
            body->state = (void (*))(u32)body_finish_object;
        }
    }
}

/* Next state after hero A's child: clears slot 0x85, and while the child and hero A are in a walking
   mode (mode & 6 of 2 or 4), hands the child to body_fx_then_place_on_partner and starts hero A's
   action 9 with effect 0x2036; then this body moves on to hero_a_place_own_target_anim10. */
void hero_a_child_next_state_anim(struct Actor *body)
{
    struct Actor *heroBody;
    struct Actor *childBody;

    heroBody = &gWorld->slots[HERO_SLOT_A]->body;
    set_slot_value(0x85, -1);
    childBody = heroBody->child;
    if ((childBody->mode & 6) == 2 || (childBody->mode & 6) == 4)
    {
        childBody->state = (void (*))(u32)body_fx_then_place_on_partner;
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroBody, 9, 0x2036, 0);
        ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 0;
    }
    body->state = (void (*))(u32)hero_a_place_own_target_anim10;
}

/* Once hero A's animation has ended and if it can still act: drops it back onto its own place
 * (its target position plus its offsets, on the ground) starting at speed 0 with gravity 0x66, and
 * starts its action 0xA (art 0x2036). hero_a_step_scaled_fx_pose waits for the landing. */
void hero_a_place_own_target_anim10(struct Actor *body)
{
    struct Actor *heroBody;
    s32 homeX;
    s32 homeY;

    heroBody = &gWorld->slots[HERO_SLOT_A]->body;
    if (((struct SpriteEntry *)heroBody->sprite)->flags & 8)
    {
        if (HERO_MODE_ACTIVE(heroBody->mode))
        {
            homeX = heroBody->baseX / 0x100 + heroBody->ofsX;
            homeY = heroBody->baseY / 0x100 + heroBody->ofsY;
            place_targets(heroBody, homeX, homeY, 0, -1);
            set_motion_speed_aux(heroBody, 0, 0x66);
        }
        if (HERO_MODE_ACTIVE(heroBody->mode))
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0xA, 0x2036, 0);
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroBody->sprite)->flags)->mode = 1;
        }
        body->state = (void (*))(u32)hero_a_step_scaled_fx_pose;
    }
}

/* State handler: moves hero A on its accelerating fall back to its own target (set up with
 * set_motion_speed_aux); once it has landed it plays sound 0x65, spawns effect 0x1E where it
 * stands, takes its landing pose (action 8: 0x204D if it has a pose, else 0x2000) and hands over
 * to hero_pair_place_both_rebuild_alt. */
void hero_a_step_scaled_fx_pose(struct Actor *body)
{
    struct Actor *heroA;
    s32 x;
    s32 y;
    s32 z;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    step_motion_scaled(heroA);
    if (heroA->flags & BODY_FLAG_MOTION_DONE)
    {
        set_slot_value(0x65, -1);
        /* positions are 8.8 fixed point, rounded toward 0 */
        x = heroA->posX;
        if (x < 0)
            x += 0xff;
        x >>= 8;
        y = heroA->posY;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        z = heroA->posZ;
        if (z < 0)
            z += 0xff;
        z >>= 8;
        effect_spawn_at(0x1E, x, y, z, heroA);
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            if (heroA->part->slot == -1)
            {
                sprite_set_action((struct SpriteObj *)heroA, 8, 0x2000, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)heroA, 8, 0x204D, 0);
            }
            ((struct SpriteModeByte *)&((struct SpriteEntry *)heroA->sprite)->flags)->mode = 1;
        }
        body->state = (void (*))(u32)hero_pair_place_both_rebuild_alt;
    }
}

/* Waits for hero A's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_place_both_rebuild_alt(void)
{
    struct Actor *body_a;
    struct Actor *body_b;
    struct ActorPart *data;
    s16 *span;
    s32 fixed;
    s32 home_x;
    s32 home_y;
    s32 home_z;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    if (((struct SpriteEntry *)body_a->sprite)->flags & SPRITE_FLAG_ANIM_DONE)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            /* home position, 24.8 fixed point to whole units (rounding toward zero) */
            data = body_b->part;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xff;
            home_x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xff;
            home_y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xff;
            home_z = fixed >> 8;
            place_targets(body_b, home_x, home_y, home_z, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            /* face along the span: mirrored when its start is not before its end */
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)body_b->sprite)->unk11)->mirror = (span = &HERO_WORK(body_b)->span.a)[0] >= span[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)body_b->sprite)->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->part;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xff;
            home_x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xff;
            home_y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xff;
            home_z = fixed >> 8;
            place_targets(body_a, home_x, home_y, home_z, -1);
            set_motion_start(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            ((struct SpriteMirrorByte *)&((struct SpriteEntry *)body_a->sprite)->unk11)->mirror = (span = &HERO_WORK(body_a)->span.a)[0] >= span[1];
            ((struct SpriteModeByte *)&((struct SpriteEntry *)body_a->sprite)->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}

/* Spawns an effect at the body's position (effect 0x3002 for sprite animations
 * 3, 5, 7, 9 and 11, effect 0 otherwise). If the body is on the field, aims its
 * motion at the partner's target point (minus 8 in X and Z), then continues
 * with body_link_partner_fx_slot9d, which moves it there. */
void body_fx_then_place_on_partner(struct Actor *body)
{
    struct Actor *partner = body->owner;

    switch (((struct SpriteEntry *)body->sprite)->anim)
    {
    case 3:
        effect_spawn_at(0x3002, body->posX / 256, body->posY / 256, body->posZ / 256, body);
        break;
    case 5:
        effect_spawn_at(0x3002, body->posX / 256, body->posY / 256, body->posZ / 256, body);
        break;
    case 7:
        effect_spawn_at(0x3002, body->posX / 256, body->posY / 256, body->posZ / 256, body);
        break;
    case 9:
        effect_spawn_at(0x3002, body->posX / 256, body->posY / 256, body->posZ / 256, body);
        break;
    case 11:
        effect_spawn_at(0x3002, body->posX / 256, body->posY / 256, body->posZ / 256, body);
        break;
    default:
        effect_spawn_at(0, body->posX / 256, body->posY / 256, body->posZ / 256, body);
        break;
    }
    if (HERO_MODE_ACTIVE(body->mode))
    {
        place_targets(body, partner->baseX / 256 + partner->ofsX - 8, partner->baseY / 256 + partner->ofsY,
                      partner->baseZ / 256 + partner->ofsZ - 8, -1);
        set_motion_speed_aux(body, 0x500, 0x33);
    }
    body->state = (void (*))(u32)body_link_partner_fx_slot9d;
}

/*
 * Moves the body (scaled motion) towards its partner. On arrival (flag 0x20) it
 * unlinks the partner, sets slot 0x9D, resolves the contact and, if the partner
 * is still shown, spawns an effect at the partner's target point: one effect id
 * per sprite animation 3, 5, 7, 9 and 11. When the animation ends, the body
 * finishes.
 */
void body_link_partner_fx_slot9d(struct Actor *body)
{
    struct Actor *partner;
    s32 fxY;
    s32 fxX;

    partner = body->owner;
    step_motion_scaled(body);
    if (body->flags & 0x20)
    {
        ((struct DataConnectBits *)&partner->part->unk111)->connect = 0;
        set_slot_value(0x9D, -1);
        ((struct CcBits *)&body->cc)->lo7 = 0x5F;
        body->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)partner, 0, 0, 0x0423458C);
        body->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2))
        {
            /* effect position: the partner's target (8.8 fixed point) plus its offset */
            switch (((struct SpriteEntry *)body->sprite)->anim)
            {
            case 3:
                fxX = partner->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += partner->ofsX;
                fxY = partner->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += partner->ofsY;
                effect_spawn_at(0x2EAC, fxX, fxY, 0, partner);
                break;
            case 5:
                fxX = partner->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += partner->ofsX;
                fxY = partner->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += partner->ofsY;
                effect_spawn_at(0x2EC5, fxX, fxY, 0, partner);
                break;
            case 7:
                fxX = partner->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += partner->ofsX;
                fxY = partner->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += partner->ofsY;
                effect_spawn_at(0x2EE3, fxX, fxY, 0, partner);
                break;
            case 9:
                fxX = partner->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += partner->ofsX;
                fxY = partner->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += partner->ofsY;
                effect_spawn_at(0x2F01, fxX, fxY, 0, partner);
                break;
            case 11:
                fxX = partner->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += partner->ofsX;
                fxY = partner->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += partner->ofsY;
                effect_spawn_at(0x2F1F, fxX, fxY, 0, partner);
                break;
            default:
                fxX = partner->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += partner->ofsX;
                fxY = partner->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += partner->ofsY;
                effect_spawn_at(0, fxX, fxY, 0, partner);
                break;
            }
        }
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
        {
            body->state = (void (*))(u32)body_finish_object;
        }
    }
}

/* Releases a body object once it has finished (tail-calls obj_release). */
void body_finish_object(struct Actor *body)
{
    obj_release((struct PoolObj *)body);
}

/* Releases the child object of hero A (the state hero A's step sets when its child should go). */
void hero_a_child_remove(void)
{
    obj_release((struct PoolObj *)gWorld->slots[HERO_SLOT_A]->body.child);
}

/* Advances the body's motion. Once that motion has finished (flags bit 5), clears the body's state so
   nothing else runs for it. */
void body_advance_end_if_active(struct Actor *body)
{
    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        body->state = 0;
    }
}

/* Once the body's sprite has finished its animation (SPRITE_FLAG_ANIM_DONE), starts the next
 * animation, clears the sprite's mode bits and returns the body to state 0. */
void body_anim_next_then_end(struct Actor *body)
{
    struct SpriteEntry *sprite;

    sprite = (struct SpriteEntry *)body->sprite;
    if (sprite->flags & SPRITE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)body, sprite->anim + 1, 0, 0);
        ((struct SpriteModeByte *)&((struct SpriteEntry *)body->sprite)->flags)->mode = 0;
        body->state = 0;
    }
}

/* Keeps stepping the body while it is more than 0x800 units from hero A's x, or is behind hero A
   and still beyond 0x800 in x; once it has come within range, it blends into hero_body_blend_to_a. */
void body_step_if_near_hero_a(struct Actor *body)
{
    struct Actor *hbody;
    s32 ax;

    hbody = &gWorld->slots[HERO_SLOT_A]->body;
    ax = hbody->posX;
    if (body->posX < ax - 0x800
        || (hbody->posZ + (hbody->ofsZ << 8) < body->posZ && ax + 0x800 < body->posX))
    {
        step_motion(body);
        return;
    }
    set_slot_value(0x9C, -1);
    body->state = (void (*))(u32)hero_body_blend_to_a;
}
