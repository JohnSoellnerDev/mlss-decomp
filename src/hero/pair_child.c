/* Hero A's child object: spawn, hop onto hero B, and the child's placement and finish steps. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/sprite_entry.h"
#include "struct/cc_bits.h"
#include "struct/sprite_mirror_byte.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/hero_inline.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"

extern struct Sys gSys;

/* Bits 1-2 of Actor.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* Actor.flags bit 5: state_stack_advance_progress has finished the current motion. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroSprite.flags bit 3: the sprite's current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 0x08

extern struct World *gWorld;

/* Idle step: once hero B is idle, hero A (if on the field) restarts its rate and progress and loses its active flag, then hands the body to hero_a_spawn_child. */
void hero_a_step16_when_b_idle(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;

    if ((void (*)(struct Actor *))gWorld->slots[HERO_SLOT_B]->body.state == 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_spawn_child;
    }
}

/* State of a hero pair scene: advances hero A's motion; once it's done, plays sound 0xAF, puts A
 * in anim 0x2036 (when drawn) and spawns its linked child sprite 0x208A, drawn 3 above A
 * (sprite->unkE), 14 px further on X and 16 px higher. Then waits in hero_a_child_anim_then_done. */
void hero_a_spawn_child(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *child;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body_a, 0x208A, (struct PoolObj *)0);
        ((struct HeroChildFlagBits *)&child->flags)->bit0 = 1;
        ((struct HeroChildFlagBits *)&child->flags)->bit2 = 1;
        child->sprite->unkE = body_a->sprite->unkE + 3;
        child->posX += 14 << 8;
        child->posZ += 16 << 8;
        body->state = (void (*)(struct Actor *))hero_a_child_anim_then_done;
    }
}

/* State of a hero pair scene: waits for hero A's animation to finish, then plays sound 0x158,
 * puts A (anim 0x2036) and its child sprite into action 1, starts an 80-frame motion for A,
 * clears unk9C/unkA0 and the timer's top 4 bits, and moves on to hero_a_press_pose_cdbd4. */
void hero_a_child_anim_then_done(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;

    if ((body_a->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x158, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 1, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 80);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        sprite_set_action((struct SpriteObj *)body_a->child, 1, 0, 0);
        (body_a->child)->sprite->flags.bits.mode = 0;
        body_a->param9C = 0;
        body_a->paramA0 = 0;
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_press_pose_cdbd4;
    }
}

void hero_a_press_pose_cdbd4(struct Actor *body)
{
    struct ActorPart *hero_a;
    struct Actor *a;
    struct Actor *b;
    struct Actor *partner;
    s32 start;
    s32 full;

    hero_a = gWorld->slots[HERO_SLOT_A];
    a = &hero_a->body;
    b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    start = 0;
    full = 0x4000;
    state_stack_advance_progress(a);

    if (a->progress < full)
        ((struct HeroFlagBits *)&a->flags)->active = 0;

    if ((HERO_WORK(a)->timing >> 12) != 0)
        goto after_zero;

    {
        u32 r;
        s32 x = start;

        if (x < 0)
            x = 0;
        if (x > 0x7FFF)
            x = 0x7FFF;
        if (HERO_WORK(a)->step <= x)
        {
            s32 t = a->progress;

            r = 1;
            if (t >= x)
                goto reached;
        }
        r = 0;
    reached:
        if (r)
        {
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_50(a, b, partner);
            else
                body_speed_100(a, b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }
    }

    if (step_in_window(a, start, full))
    {
        set_body_part((struct SpriteObj *)a, 1, 0x1E, 0, 1);
        if ((gSys.keys[1].pressed & 1) != 0)
            HERO_WORK(a)->timing = (HERO_WORK(a)->timing & 0xFFF) | 0x2000;
    }

    if ((HERO_WORK(a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(a, full))
    {
        world_mode_set_bit4();
        HERO_WORK(a)->timing = (HERO_WORK(a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a);
        goto after_zero;
    }

    if (a->progress > full)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    HERO_WORK(a)->timing = (HERO_WORK(a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a);

after_zero:
    {
        s32 tmode = HERO_WORK(a)->timing >> 12;
        if (tmode != 0 && step_in_window(a, start, full) && tmode == 2)
        {
            s32 n = a->param9C++;
            s32 limit;
            if ((gWorld->flags2BF.byte & 0xC0) == 0)
                limit = 8 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x70, n + 0xF);
            else if ((gWorld->flags2BF.byte & 0xC0) == 0x40)
                limit = 0x14 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(400, n + 0x15);
            else
                limit = 0x1E - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(900, n + 0x1F);
            if (a->paramA0 < limit)
            {
                a->paramA0++;
                body_set_pose(3, a, 0, -0x20);
            }
            HERO_WORK(a)->timing &= 0xFFF;
        }
    }

    if ((a->flags & 0x20) != 0)
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a);
        if (a->paramA0 > 0)
        {
            b->paramA4 = 0;
            obj_release((struct PoolObj *)a->child);
            if (HERO_MODE_ACTIVE(a->mode))
                a->state = (void (*)(struct Actor *))hero_a_spawn_linked_child;
        }
        else
        {
            set_slot_value(0xAE, -1);
            if (HERO_MODE_ACTIVE(a->mode))
            {
                sprite_set_action((struct SpriteObj *)a, 2, 0x2036, 0);
                a->sprite->flags.bits.mode = 1;
            }
            sprite_set_action((struct SpriteObj *)a->child, 1, 0x2092, 0);
            ((struct HeroChildFlagBits *)&(a->child)->flags)->bit0 = 0;
            (a->child)->sprite->flags.bits.mode = 0;
            if (HERO_MODE_ACTIVE(a->child->mode))
            {
                struct Actor *child;
                u16 height;
                s32 dx = (b->posX - a->posX) / 0x200;
                place_targets(a->child, a->baseX / 0x100 + a->ofsX + dx,
                              a->baseY / 0x100 + a->ofsY, 0, -1);
                child = a->child;
                height = 0x28;
                child->arcHeight = height;
                set_motion_offsets(a->child, 0x500);
            }
            body->state = (void (*)(struct Actor *))hero_a_child_place_on_b;
        }
    }
}

/* Actor.flags bit set by step_motion / state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* Actor.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)


/* Moves hero A's child until its motion is done. Then sound 0x9C plays and an active child jumps
   (height 0x28, offsets 0x500) to hero B's spot: 6 px right of hero B's target plus its offsets, at
   height 0xC. hero_a_child_fade_b_step30 takes over. */
void hero_a_child_place_on_b(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    u16 height;
    struct Actor *child;

    step_motion(body_a->child);
    if (((body_a->child)->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x9C, -1);
        if (HERO_MODE_ACTIVE(body_a->child->mode))
        {
            place_targets(body_a->child, body_b->baseX / 0x100 + body_b->ofsX + 6,
                          body_b->baseY / 0x100 + body_b->ofsY, 0xC, -1);
            child = body_a->child;
            height = 0x28;
            child->arcHeight = height;
            set_motion_offsets(body_a->child, 0x500);
        }
        body->state = (void (*)(struct Actor *))hero_a_child_fade_b_step30;
    }
}

/* Moves hero A's child (jumping onto hero B) until its motion is done. Then the child stops its
   action and is drawn one priority step in front of hero B (unk75), sound 0x104 plays, hero B plays
   action 0 (sprite 0x2065) and restarts its progress over 30 frames, and hero_b_follow_tracked takes over. */
void hero_a_child_fade_b_step30(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion(body_a->child);
    if (((body_a->child)->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        sprite_set_action((struct SpriteObj *)body_a->child, 0, 0, 0);
        ((struct HeroChildFlagBits *)&(body_a->child)->flags)->bit0 = 0;
        (body_a->child)->sprite->flags.bits.mode = 0;
        (body_a->child)->drawDepth = body_b->drawDepth - 1;
        set_slot_value(0x104, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2065, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->motionStart = HERO_RATE_FRAMES(0x1E);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = (void (*)(struct Actor *))hero_b_follow_tracked;
    }
}

/* Waits out hero B's 30-frame progress window (started by hero_a_child_fade_b_step30). Then sound
   0xA7 plays, hero B plays action 1 (sprite 0x2065) and walks at speed 0x380 to 16 px left of the
   tracked object's last position (its sprite's y offset added), and hero_b_child_follow_partner
   takes over. */
void hero_b_follow_tracked(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 x;
    s32 y;

    state_stack_advance_progress(body_b);
    if ((body_b->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0xA7, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 1, 0x2065, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            s32 offsetY = body_b->sprite->y;
            x = (s16)obj_last_x(tracked_obj()) - 0x10;
            y = (s16)obj_last_y(tracked_obj()) + offsetY;
            place_targets(body_b, x, y, 0, -1);
            set_motion_start(body_b, 0x380);
        }
        body->state = (void (*)(struct Actor *))hero_b_child_follow_partner;
    }
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

extern const u8 gUnk_0800E210[];

/* Hero B moves toward its target, carrying hero A's child along in X. On arrival an active hero A
 * starts action 3 (0x2036); hero B and hero A's child jump 0x10E pixels to the right and onto the
 * partner's Y, an active hero B walks to 8 pixels right of the partner's target point (speed
 * 0x380), and the state moves on to hero_b_active_link_partner_anchor. */
void hero_b_child_follow_partner(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;

    step_motion(body_b);
    (body_a->child)->posX += body_b->posX - body_b->baseX;
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 3, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body_b->posX += 0x10E00;
        body_b->baseX = body_b->posX;
        body_b->baseY = body_b->posY = partner->posY;
        (body_a->child)->posX += 0x10E00;
        (body_a->child)->posY = partner->posY;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX + 8,
                          partner->baseY / 0x100 + partner->ofsY, 0, -1);
            set_motion_start(body_b, 0x380);
        }
        body->state = (void (*)(struct Actor *))hero_b_active_link_partner_anchor;
    }
}

/* Hero B moves toward its target, carrying hero A's child along in X. On arrival (flag 0x20) it
 * plays sound 0x55, resets its scale, resolves the contact with its partner and, while the
 * partner is shown or linked (data bit 1 of unk111), spawns effect 0x7D at the partner's target
 * point. An active hero B then starts action 2 (0x2065), and the state moves on to
 * hero_b_finish_child_anim9_alt. */
void hero_b_active_link_partner_anchor(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;

    step_motion(body_b);
    (body_a->child)->posX += body_b->posX - body_b->baseX;
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x55, -1);
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, (s32)(gUnk_0800E210 + 0x1E7C));
        body_b->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            effect_spawn_at(0x7D, partner->baseX / 0x100 + partner->ofsX,
                            partner->baseY / 0x100 + partner->ofsY, 0, partner);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 2, 0x2065, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_finish_child_anim9_alt;
    }
}

/*
 * Hero pair state: once hero B's sprite animation has played out, plays sound 0x53 and sends hero B
 * and then hero A (each only while active) to the rest position in its data (8.8 fixed point, speed
 * 0x400), gives it the standing action, faces it along its move, clears its sprite mode and hands
 * it to enter_finish_rebuild.
 */
void hero_pair_place_both_finish_sprite(struct Actor *body)
{
    struct Actor *bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *bodyB = &gWorld->slots[HERO_SLOT_B]->body;

    if ((bodyB->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            place_targets(bodyB, bodyB->part->targetX / 0x100, bodyB->part->targetY / 0x100,
                          bodyB->part->targetH / 0x100, -1);
            set_motion_start(bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->part->slot == -1)
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyB, 0, HERO_ACTION_STAND_POSED, 0);
            {
                /* face left unless the move goes right (span.a = start x, span.b = target x) */
                struct Sprite *sprite = bodyB->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &HERO_WORK(bodyB)->span;

                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            bodyB->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            place_targets(bodyA, bodyA->part->targetX / 0x100, bodyA->part->targetY / 0x100,
                          bodyA->part->targetH / 0x100, -1);
            set_motion_start(bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->part->slot == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 0, HERO_ACTION_STAND_POSED, 0);
            {
                struct Sprite *sprite = bodyA->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &HERO_WORK(bodyA)->span;

                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            bodyA->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
}

/* Hero A spawns a linked child object just in front of it and links its partner; the child,
 * hero A and hero B start their actions, A's child flies to hero B, then A waits in
 * hero_a_child_window_eb9c. */
void hero_a_spawn_linked_child(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    struct Actor *child;
    struct Actor *aChild;
    u16 height;

    ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 1;
    body_a->paramA0 = body_a->paramA0 - 1;
    child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body_a, 0, (struct PoolObj *)0);
    /* drawn right above hero A, 14 px ahead and 16 px up */
    child->drawDepth = body_a->drawDepth + 1;
    child->posX += 0xE00;
    child->posZ += 0x1000;
    ((struct HeroChildFlagBits *)&child->flags)->bit0 = 0;
    ((struct HeroChildFlagBits *)&child->flags)->bit2 = 1;
    child->sprite->unkE = body_a->sprite->unkE - 3;
    set_slot_value(0x9C, -1);
    if (HERO_MODE_ACTIVE(child->mode))
    {
        sprite_set_action((struct SpriteObj *)child, 1, 0x2092, 0);
        child->sprite->flags.bits.mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2036, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 0, 0x2054, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_a->child->mode))
    {
        place_targets(body_a->child, body_b->baseX / 0x100 + body_b->ofsX + 6,
                      body_b->baseY / 0x100 + body_b->ofsY, 0xC, -1);
        aChild = body_a->child;
        height = 0x64;
        aChild->arcHeight = height;
        set_motion_offsets(body_a->child, 0x400);
    }
    HERO_WORK(body_a->child)->timing = HERO_WORK(body_a->child)->timing & 0xFFF;
    body->state = (void (*)(struct Actor *))hero_a_child_window_eb9c;
}



struct HeroBit0
{
    u8 bit0 : 1;
    u8 unk1 : 7;
} __attribute__((packed));

/* Hero A's child steps through a window: speed and layer changes at the first mark, a body part
   and the B key for hero B inside the window, the end mark, then hero B's pose or the next state. */
void hero_a_child_window_eb9c(struct Actor *body)
{
    struct Actor *hero_a;
    struct Actor *hero_b;
    struct Actor *partner;
    s32 step_end;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    u32 mode_bits;

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_end = 0x4000;
    step_motion(hero_a->child);
    rate = (s16)(hero_a->child)->motionStart;
    lead24 = step_end - rate * 24;
    lead22 = step_end - (rate * 12 - rate) * 2;
    mid = lead22;
    step_end -= rate * 9;

    if ((hero_a->child)->progress < step_end)
    {
        ((struct HeroActiveBits *)&(hero_a->child)->flags)->active = 0;
    }

    if ((HERO_WORK(hero_a->child)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a->child, lead24))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_50(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(hero_a->child, mid, step_end))
    {
        set_body_part((struct SpriteObj *)hero_b, 2, 0, -0x28, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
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
            HERO_WORK(hero_a->child)->timing &= 0xFFF;
            HERO_WORK(hero_a->child)->timing |= 0x2000;
        }
    }

    if ((HERO_WORK(hero_a->child)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a->child, step_end))
    {
        world_mode_set_bit5();
        HERO_WORK(hero_a->child)->timing &= 0xFFF;
        HERO_WORK(hero_a->child)->timing |= 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)hero_b);
        goto after_zero;
    }

    if ((hero_a->child)->progress > step_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 2) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(hero_a->child)->timing &= 0xFFF;
    HERO_WORK(hero_a->child)->timing |= 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(hero_a, hero_b, partner);
    else
        body_speed_100(hero_a, hero_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)hero_b);

after_zero:
    {
        s32 timer_mode = HERO_WORK(hero_a->child)->timing >> 12;

        if (timer_mode != 0 && step_in_window(hero_a->child, lead22, step_end) && timer_mode == 2)
        {
            if ((s32)hero_b->paramA4 <= 1)
            {
                hero_b->paramA4++;
                body_set_pose(1, hero_b, 0, -0x28);
            }
            else
            {
                body_set_pose(2, hero_b, 0, -0x28);
            }
            hero_a->state = 0;
            if (((hero_a->child)->mode & 6) == 2 || ((hero_a->child)->mode & 6) == 4)
                (hero_a->child)->state = (void (*)(struct Actor *))hero_b_anim_and_step_rate8;
            return;
        }
    }

    if (((hero_a->child)->flags & 0x20) == 0)
        return;

    sprite_set_action((struct SpriteObj *)hero_a->child, 0, 0, 0);
    ((struct HeroBit0 *)&(hero_a->child)->flags)->bit0 = 1;
    (hero_a->child)->sprite->flags.bits.mode = 0;
    (hero_a->child)->drawDepth = hero_b->drawDepth - 1;
    set_slot_value(0x104, -1);
    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        sprite_set_action((struct SpriteObj *)hero_b, 0, 0x2065, 0);
        hero_b->sprite->flags.bits.mode = 0;
    }
    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        hero_b->motionStart = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 0x1E);
        hero_b->progress = 0;
        ((struct HeroActiveBits *)&hero_b->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_b_follow_tracked_place;
}

/* Advances hero B's motion until it's done (flags bit 5). Then plays sound 0xA7 and, if hero B is in
   mode 2 or 4, gives it sprite action 0x2065 and starts it (speed 0x380) toward 16 pixels left of
   the tracked object's last position, its Y shifted by hero B's own Y; then moves on to
   hero_b_match_partner. */
void hero_b_follow_tracked_place(struct Actor *body)
{
    struct ActorPart *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;
    s32 x;
    s32 y;

    state_stack_advance_progress(bodyB);
    if ((bodyB->flags & 0x20) != 0)
    {
        set_slot_value(0xA7, -1);
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)bodyB, 1, 0x2065, 0);
            bodyB->sprite->flags.bits.mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            s32 ownY = bodyB->posY / 0x100;
            x = (s16)obj_last_x(tracked_obj()) - 0x10;
            y = (s16)obj_last_y(tracked_obj()) + ownY;
            place_targets(bodyB, x, y, 0, -1);
            set_motion_start(bodyB, 0x380);
        }
        body->state = (void (*)(struct Actor *))hero_b_match_partner;
    }
}

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

/* HeroWork.timing bits 0-11 count how often the current move has repeated; the upper bits are flags. */
#define HERO_TIMER_COUNT_MASK 0xFFF

/*
 * Moves hero B on toward its motion target, carrying hero A's child along by the same
 * x step. Once B arrives: plays A's action 3 (0x2036), shifts B and A's child 270 px
 * to the right onto the partner's row, then sends B to 8 px right of the partner's
 * target (speed 0x380) and goes on to hero_b_partner_link_fx.
 */
void hero_b_match_partner(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;

    step_motion(body_b);
    (body_a->child)->posX += body_b->posX - body_b->baseX;
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 3, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        // 270 px in 8.8 fixed point.
        body_b->posX += 0x10E00;
        body_b->baseX = body_b->posX;
        body_b->baseY = body_b->posY = partner->posY;
        (body_a->child)->posX += 0x10E00;
        (body_a->child)->posY = partner->posY;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, partner->baseX / 0x100 + partner->ofsX + 8,
                          partner->baseY / 0x100 + partner->ofsY, 0, -1);
            set_motion_start(body_b, 0x380);
        }
        body->state = (void (*)(struct Actor *))hero_b_partner_link_fx;
    }
}

/*
 * Moves hero B on toward its motion target, carrying hero A's child along by the same
 * x step. Once B arrives (HERO_FLAG_MOTION_DONE): unlinks the partner, plays sound 0x63,
 * resets B's cc bits and scale, resolves B's contact with the partner and counts it,
 * spawns effect 0x7D at the partner when it still has unkF6 left (or unk111 bit 1),
 * plays B's action 2 (0x2065) and goes on to hero_b_finish_child_anim9.
 */
void hero_b_partner_link_fx(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;

    step_motion(body_b);
    (body_a->child)->posX += body_b->posX - body_b->baseX;
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
        set_slot_value(0x63, -1); /* plays sound 0x63 */
        ((struct HeroCcBits *)&hero_b->body.cc)->low = 0;
        hero_b->body.scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, (s32)(gUnk_0800E210 + 0x1F7C));
        body_b->count++;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            effect_spawn_at(0x7D, partner->baseX / 0x100 + partner->ofsX,
                            partner->baseY / 0x100 + partner->ofsY, 0, partner);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 2, 0x2065, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_b_finish_child_anim9;
    }
}

/* Waits for hero B's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_place_both_finish_sprite_alt(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets(body_b, body_b->part->targetX / 0x100, body_b->part->targetY / 0x100,
                          body_b->part->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            {
                struct Sprite *sprite = body_b->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &HERO_WORK(body_b)->span;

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
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            place_targets(body_a, body_a->part->targetX / 0x100, body_a->part->targetY / 0x100,
                          body_a->part->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            {
                struct Sprite *sprite = body_a->sprite;
                s32 flip = 0;
                struct HeroSpan *span = &HERO_WORK(body_a)->span;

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

/* Plays sound 0xAF; hero B (if active) takes action 2 (0x2054) in sprite mode 1 and starts a new
 * progress over 8 frames (rate 0x4000 / 8), then the state goes on with
 * hero_pair_place_partner_height. */
void hero_b_anim_and_step_rate8(struct Actor *body)
{
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    set_slot_value(0xAF, -1);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2054, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))hero_pair_place_partner_height;
}

/*
 * Steps hero B's state stack and this body's motion; once hero B has reached its target: sound 0x7D,
 * and (if active) sends this body jumping (speed 0x800) to 10 px below the partner's top, the jump's
 * height being the partner's top height plus 0x400 / (h * h / 64 + 32). Then faces it the other way,
 * clears both repeat counts and goes on to hero_a_release_body_cf9f4.
 */
void hero_pair_place_partner_height(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;
    s32 height;

    state_stack_advance_progress(body_b);
    step_motion(body);
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x7D, -1);
        if (HERO_MODE_ACTIVE(body->mode))
        {
            place_targets(body, partner->baseX / 0x100 + partner->ofsX,
                          partner->baseY / 0x100 + partner->ofsY,
                          partner->baseZ / 0x100 + partner->ofsZ - 10, -1);
            /* the partner's own top: its offset when it is its data's main body, else its frame's */
            if ((u8 *)partner == (u8 *)partner->part + 8)
            {
                height = partner->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)partner, 0);
                height = partner->unk47;
            }
            height = height + partner->baseZ / 0x100;
            height = height + MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x400, (height * height) / 64 + 32);
            body->arcHeight = height;
            set_motion_offsets(body, 0x800);
        }
        ((struct HeroMirrorBits *)&body->sprite->mirror)->flip = 1;
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & HERO_TIMER_COUNT_MASK;
        body->paramA8 = 1;
        HERO_WORK(body)->timing = HERO_WORK(body)->timing & HERO_TIMER_COUNT_MASK;
        body->state = (void (*)(struct Actor *))hero_a_release_body_cf9f4;
    }
}

/* Hero A releases its body: it copies the body's step, rate and progress, then (while the mode bits
   0xC0 are set) runs its step window, where the A key sets the top nibble of its timer (a pending
   command, low 12 bits kept). A pending command of 2 hands the hero on to hero_a_place_targets_anim5
   or body_step_if_near_hero_a. Once the body's flag 0x20 is set, the contact is dropped, the body is
   released, and both heroes get their targets, sprite actions and finish rebuild again. */
void hero_a_release_body_cf9f4(struct Actor *body)
{
    s32 stepLo;
    s32 stepLoAfter;
    s32 stepEnd;
    struct ActorPart *hero_a;
    struct Actor *body_a;
    struct Actor *body_b;
    struct Actor *partner;
    s32 rate;
    s32 leadStep;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    stepEnd = 0x4000;
    step_motion(body);
    HERO_WORK(body_a)->step = HERO_WORK(body)->step;
    body_a->motionStart = body->motionStart;
    body_a->progress = body->progress;

    if ((gWorld->mode.byte & 0xC0) != 0)
    {
        rate = (s16)body_a->motionStart;
        leadStep = rate * 2;
        stepLo = rate << 2;
        stepLoAfter = stepLo;
        stepEnd = rate * 9;

        if (body_a->progress < stepEnd)
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;

        if ((HERO_WORK(body_a)->timing >> 12) != 0)
            goto after_zero;

        if (step_reached(body_a, leadStep))
        {
            if ((gWorld->flagsC.byte & 8) != 0)
                body_speed_30(body_a, body_b, partner);
            else
                body_speed_100(body_a, body_b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(body_a, stepLo, stepEnd))
        {
            set_body_part((struct SpriteObj *)body_a, 0xFF000001, 0x18, -0x18, 0);
            if ((gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(7, body_a, 0x20, -0x20);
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

        if ((gSys.keys[1].pressed & 0xFF000001) == 0)
        {
            if ((gSys.keys[1].pressed & 3) == 0)
                goto after_zero;
        }

        world_mode_set_bit4();
        if ((gWorld->mode.bits.m2 & 0xFFFFFE) != 0)
            goto after_zero;

        HERO_WORK(body_a)->timing = (HERO_WORK(body_a)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        body_set_pose(6, body_a, 0x20, -0x20);

    after_zero:
        {
            s32 timerMode = HERO_WORK(body_a)->timing >> 12;

            if (timerMode != 0 && step_in_window(body_a, stepLoAfter, stepEnd) && timerMode == 2)
            {
                if (HERO_MODE_ACTIVE(body->mode))
                    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))body_step_if_near_hero_a;
                if (HERO_MODE_ACTIVE(body_a->mode))
                    body_a->state = (void (*)(struct Actor *))hero_a_place_targets_anim5;
                return;
            }
        }
    }

    if (body_a->paramA0 > 0)
    {
        if (step_reached(body, stepEnd) && body->paramA8 != 0)
        {
            body->paramA8 = 0;
            if (HERO_MODE_ACTIVE(body_a->mode))
                body_a->state = (void (*)(struct Actor *))hero_a_spawn_linked_child;
        }
    }

    if ((body->flags & 0x20) == 0)
        return;

    set_slot_value(0x63, -1);
    ((struct HeroCcBits *)&body->cc)->low = 0x28;
    body->scale = 0x100;
    resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)partner, 0, 0, 0x0413428C);
    body->count++;
    if (partner->part->hp > 0 || (partner->part->unk111 & 2))
        effect_spawn_at(0x6A, partner->baseX / 0x100 + partner->ofsX, partner->baseY / 0x100 + partner->ofsY, 0, partner);
    obj_release((struct PoolObj *)body);
    if (body_a->child != 0)
        return;
    if (body_a->paramA0 > 0)
        return;

    ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
    if (partner->part->hp == 0)
        obj_stop(partner);

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        place_targets(body_b, body_b->part->targetX / 0x100, body_b->part->targetY / 0x100, body_b->part->targetH / 0x100, -1);
        set_motion_start(body_b, 0x400);
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        struct HeroSpan *span;

        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &HERO_WORK(body_b)->span)->a >= span->b;
        body_b->sprite->flags.bits.mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->state = 0;
        enter_finish_rebuild(body_b);
    }

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets(body_a, body_a->part->targetX / 0x100, body_a->part->targetY / 0x100, body_a->part->targetH / 0x100, -1);
        set_motion_start(body_a, 0x400);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        struct HeroSpan *span;

        if (body_a->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &HERO_WORK(body_a)->span)->a >= span->b;
        body_a->sprite->flags.bits.mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        body_a->state = 0;
        enter_finish_rebuild(body_a);
    }
}

struct HeroStepBits
{
    u8 low : 5;
    u8 step : 3;
};



/*
 * State of an object hero A threw: it glides towards hero A in x/y (by 26/256 every frame) and
 * sinks towards z 0x5000. Once it is down to 0x80 above its target z it plays sound 0x120 and
 * lands on the oldest object in A's child list (the last one): a later object is released and
 * counts as one more on the oldest (unk9C, which the oldest itself resets to 0). Every odd count
 * while the oldest's animation is at most 0xA, the pile grows: the oldest plays its next
 * animation (step bits = count / 3) and goes to body_anim_next_then_end; otherwise an active
 * oldest object goes to hero_start_step_eighth.
 */
void hero_body_blend_to_a(struct Actor *body)
{
    struct Actor *node = &gWorld->slots[HERO_SLOT_A]->body;
    u32 count;
    void (*next)(struct Actor *);

    body->posX = (body->posX * 0xE6 + node->posX * 0x1A) / 256;
    body->posY = (body->posY * 0xE6 + node->posY * 0x1A) / 256;
    body->posZ = (body->posZ * 0xE6 + 0x82000) / 256; /* 0x82000 = 0x1A * 0x5000 */
    if (body->baseZ + 0x80 < body->posZ)
        return;
    set_slot_value(0x120, -1); /* plays sound 0x120 */
    body->posZ -= 0x300;
    /* the oldest child: the end of hero A's child list */
    for (;;)
    {
        node = node->child;
        if (node->child == 0)
            break;
    }
    if (body != node)
    {
        obj_release((struct PoolObj *)body);
        body = node;
    }
    else
    {
        body->param9C = 0;
    }
    count = body->param9C + 1;
    body->param9C = count;
    if ((((u8)count ^ 1) & 1) != 0 || body->sprite->anim > 0xA)
    {
        if (HERO_MODE_ACTIVE(body->mode))
            next = hero_start_step_eighth;
        else
            return;
    }
    else
    {
        ((struct HeroStepBits *)&body->flags78)->step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(count, 3);
        sprite_set_action((struct SpriteObj *)body, body->sprite->anim + 1, 0, 0);
        body->sprite->flags.bits.mode = 1;
        next = (void (*)(struct Actor *))body_anim_next_then_end;
    }
    body->state = (void (*)(struct Actor *))next;
}

/* Starts an eighth-of-a-step motion on an active hero body: the rate is
   one eighth of full speed (0x4000 / 8), progress restarts at 0, the
   motion-done flag is cleared, and the body advances until it is set. */
void hero_start_step_eighth(struct Actor *body)
{
    if (HERO_MODE_ACTIVE(body->mode))
    {
        body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body->progress = 0;
        ((struct HeroFlagBits *)&body->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))body_advance_end_if_active;
}

/*
 * Sets bits 6-7 of gWorld->mode.byte. If hero A is shown (HERO_MODE_ACTIVE), he hops 0x14 high
 * (set_motion_offsets, speed 0x800) from where he stands to that spot plus his ofsX/ofsY, then
 * plays action 5 (arg 0x2000 without a pose, 0x204D with one) with sprite mode 1. His sprite is
 * mirrored either way; next state: hero_pair_clear_anim_mirror.
 */
void hero_a_place_targets_anim5(struct Actor *body)
{
    struct Actor *heroA;
    u8 mode;

    mode = gWorld->mode.byte;
    gWorld->mode.byte = mode | 0xC0;
    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    if (HERO_MODE_ACTIVE(heroA->mode))
    {
        s32 x = (heroA->baseX / 256) + heroA->ofsX;
        s32 y = (heroA->baseY / 256) + heroA->ofsY;
        place_targets(heroA, x, y, 0, -1);
        {
            u16 arcHeight = 0x14;
            heroA->arcHeight = arcHeight;
        }
        set_motion_offsets(heroA, 0x800);
    }
    if (HERO_MODE_ACTIVE(heroA->mode))
    {
        if (heroA->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)heroA, 5, 0x2000, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)heroA, 5, 0x204D, 0);
        }
        heroA->sprite->flags.bits.mode = 1;
    }
    ((struct HeroMirrorBits *)&heroA->sprite->mirror)->flip = 1;
    body->state = (void (*)(struct Actor *))hero_pair_clear_anim_mirror;
}

/* State: steps hero A's hop from hero_a_place_targets_anim5. When it lands, plays sound 0x65, puts
   both heroes that are shown back to action 0 unmirrored with sprite mode 0, then mirrors hero A
   again and continues in hero_a_spawn_child_counted. */
void hero_pair_clear_anim_mirror(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[HERO_SLOT_A];
    struct Actor *a = &heroA->body;
    struct ActorPart *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *b = &heroB->body;

    step_motion(a);
    if ((a->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x65, -1);
        if (HERO_MODE_ACTIVE(b->mode))
        {
            sprite_set_action((struct SpriteObj *)b, 0, -1, 0);
            ((struct HeroMirrorBits *)&b->sprite->mirror)->flip = 0;
            b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(a->mode))
        {
            sprite_set_action((struct SpriteObj *)a, 0, -1, 0);
            ((struct HeroMirrorBits *)&a->sprite->mirror)->flip = 0;
            a->sprite->flags.bits.mode = 0;
        }
        ((struct HeroMirrorBits *)&a->sprite->mirror)->flip = 1;
        body->state = (void (*)(struct Actor *))hero_a_spawn_child_counted;
    }
}

/*
 * Hero A's scripted sequence, one spawn per call while A's counter unkA0 lasts: each call spawns
 * object 0x208A as A's newest child (obj_spawn_linked puts it at the head of A's child list), 14
 * pixels ahead of A and 16 up, plays A's and B's press poses and sends the new object in a 0x64-high
 * jump to 6 pixels right of B's target; then waits in hero_a_step_press_pose_d0878. Once the counter
 * is used up and A's child has stopped, A goes to hero_a_place_at_b_target.
 * ((mode & 6) == 2 or 4: a body that is shown and can be animated.)
 */
void hero_a_spawn_child_counted(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *spawned;

    if ((s32)body_a->paramA0 <= 0)
    {
        if ((void (*)(struct Actor *))(body_a->child)->state == 0)
        {
            if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
            {
                body_a->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_a_place_at_b_target;
            }
        }
    }
    else
    {
        set_slot_value(0x9C, -1);
        body_a->paramA0 = body_a->paramA0 - 1;
        spawned = (struct Actor *)obj_spawn_linked((struct PoolObj *)body_a, 0x208A, (struct PoolObj *)0);
        spawned->posX += 0xE00;
        spawned->posZ += 0x1000;
        ((struct HeroChildFlagBits *)&spawned->flags)->bit0 = 0;
        ((struct HeroChildFlagBits *)&spawned->flags)->bit2 = 1;
        spawned->sprite->unkE = body_a->sprite->unkE - 3;
        if ((spawned->mode & 6) == 2 || (spawned->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)spawned, 1, 0x2092, 0);
            spawned->sprite->flags.bits.mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 2, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        ((struct HeroMirrorBits *)&body->sprite->mirror)->flip = 0;
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2054, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        {
            struct Actor *newest = body_a->child;

            /* it jumps to 6 pixels right of B's target, 12 up */
            if ((newest->mode & 6) == 2 || (newest->mode & 6) == 4)
            {
                s32 x = (body_b->baseX / 256) + body_b->ofsX + 6;
                s32 y = (body_b->baseY / 256) + body_b->ofsY;
                place_targets(newest, x, y, 0xC, -1);
                {
                    struct Actor *jumper = body_a->child;
                    u16 height = 0x64;
                    jumper->arcHeight = height;
                }
                set_motion_offsets(body_a->child, 0x400);
            }
        }
        HERO_WORK(body_a->child)->timing = HERO_WORK(body_a->child)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_a_step_press_pose_d0878;
    }
}

/* Hero A steps while the B key is held in the press window: poses and frames change at the
   window marks, a press sets the timer mode, and the end of the press hands the body on. */
void hero_a_step_press_pose_d0878(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    s32 end;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    u32 m;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    end = 0x4000;
    step_motion(heroA->child);
    rate = (s16)(heroA->child)->motionStart;
    lead24 = end - rate * 24;
    lead22 = end - (rate * 12 - rate) * 2;
    mid = lead22;
    end -= rate * 9;

    if ((heroA->child)->progress < end)
    {
        ((struct HeroFlagBits *)&(heroA->child)->flags)->active = 0;
    }

    if ((HERO_WORK(heroA->child)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA->child, lead24))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_50(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA->child, mid, end))
    {
        set_body_part((struct SpriteObj *)heroB, 2, 0, -0x28, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, heroB, 0, -0x28);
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
            HERO_WORK(heroA->child)->timing &= 0xFFF;
            HERO_WORK(heroA->child)->timing |= 0x2000;
        }
    }

    if ((HERO_WORK(heroA->child)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA->child, end))
    {
        world_mode_set_bit5();
        HERO_WORK(heroA->child)->timing &= 0xFFF;
        HERO_WORK(heroA->child)->timing |= 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroB);
        goto after_zero;
    }

    if ((heroA->child)->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 2) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    HERO_WORK(heroA->child)->timing &= 0xFFF;
    HERO_WORK(heroA->child)->timing |= 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroB);
    body_set_pose(6, heroB, 0, -0x28);

after_zero:
    {
        s32 tmode = HERO_WORK(heroA->child)->timing >> 12;

        if (tmode != 0 && step_in_window(heroA->child, lead22, end) && tmode == 2)
        {
            if (heroB->paramA4 <= 1)
            {
                heroB->paramA4++;
                body_set_pose(1, heroB, 0, -0x28);
            }
            else
            {
                body_set_pose(2, heroB, 0, -0x28);
            }
            heroA->state = 0;
            if (HERO_MODE_ACTIVE(heroA->child->mode))
                (heroA->child)->state = (void (*)(struct Actor *))hero_b_anim_and_step_rate8_alt;
            return;
        }
    }

    if (((heroA->child)->flags & 0x20) == 0)
        return;

    set_slot_value(0x104, -1);
    sprite_set_action((struct SpriteObj *)heroA->child, 0, 0, 0);
    ((struct HeroChildFlagBits *)&(heroA->child)->flags)->bit0 = 1;
    (heroA->child)->sprite->flags.bits.mode = 0;
    (heroA->child)->drawDepth = heroB->drawDepth - 1;
    m = heroA->mode & 6;
    if (m == 2 || m == 4)
    {
        sprite_set_action((struct SpriteObj *)heroA, 4, 0x2036, 0);
        heroA->sprite->flags.bits.mode = 1;
    }
    m = heroB->mode & 6;
    if (m == 2 || m == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 3, 0x2065, 0);
        heroB->sprite->flags.bits.mode = 1;
    }
    body->state = (void (*)(struct Actor *))hero_a_child_finish_place;
}

/* Once hero B's animation is done: plays sound 0x11F, B (if shown) plays pose 0x2054's follow-up
 * 0x204D, A's child is released and, if shown, sent to A's target (plus A's offsets, 8 up) with
 * set_motion_speed_aux(0, 0x66). Then waits in hero_a_child_wait_active. */
void hero_a_child_finish_place(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x11F, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        obj_release((struct PoolObj *)body_a->child);
        if (HERO_MODE_ACTIVE(body_a->child->mode))
        {
            s32 x = (body_a->baseX / 256) + body_a->ofsX;
            s32 y = (body_a->baseY / 256) + body_a->ofsY;
            s32 z = (body_a->baseZ / 256) + 8;
            place_targets(body_a->child, x, y, z, -1);
            set_motion_speed_aux(body_a->child, 0, 0x66);
        }
        body->state = (void (*)(struct Actor *))hero_a_child_wait_active;
    }
}


/*
 * Steps hero A's child until its motion reaches the target. Then clears slot 0x9C and, for each of
 * hero A and its child that is in an active mode, places it on its partner (hero A plays action 5
 * with arg 0x2036 in sprite mode 1). The body moves on to hero_pair_place_both_finish_a_idle.
 */
void hero_a_child_wait_active(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;

    step_motion_scaled(body_a->child);
    if (((body_a->child)->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x9C, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2036, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->child->mode))
        {
            (body_a->child)->state = (void (*)(struct Actor *))hero_child_place_on_partner;
        }
        body->state = (void (*)(struct Actor *))hero_pair_place_both_finish_a_idle;
    }
}

/* Once hero A's sprite animation has ended and it carries no child: plays sound slot 0x53, and each
   hero in turn (B, then A) walks back to its home spot (its data's target, in 1/256 pixels), takes
   its idle action facing along its span, and clears its state to enter the finish rebuild. */
void hero_pair_place_both_finish_a_idle(struct Actor *body)
{
    struct ActorPart *hero_b;
    struct Actor *body_a;
    struct Actor *body_b;
    struct ActorPart *data;
    s16 *span;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    body_b = &hero_b->body;
    if ((body_a->sprite->flags.byte & 8) == 0)
        return;
    if (body_a->child != NULL)
        return;
    set_slot_value(0x53, -1);
    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
    {
        data = body_b->part;
        place_targets(body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
        set_motion_start(body_b, 0x400);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &HERO_WORK(body_b)->span.a)[0] >= span[1];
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
        place_targets(body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
        set_motion_start(body_a, 0x400);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &HERO_WORK(body_a)->span.a)[0] >= span[1];
        body_a->sprite->flags.bits.mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = (void (*)(struct Actor *))NULL;
        enter_finish_rebuild(body_a);
    }
}


/* Child state set by hero_a_child_wait_active: if hero A's child is in play, it jumps (height 0x20,
 * speed 0x800) onto its partner's target plus the partner's offsets, 8 px lower. Then it goes on to
 * hero_a_child_link_partner_fx. */
void hero_child_place_on_partner(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *partner = body->owner;
    struct Actor *child = body_a->child;

    if (HERO_MODE_ACTIVE(child->mode))
    {
        s32 x = (partner->baseX / 256) + partner->ofsX;
        s32 y = (partner->baseY / 256) + partner->ofsY;
        s32 z = (partner->baseZ / 256) + partner->ofsZ - 8;
        place_targets(child, x, y, z, -1);
        {
            struct Actor *jumper = body_a->child;
            u16 height = 0x20;
            jumper->arcHeight = height;
        }
        set_motion_offsets(body_a->child, 0x800);
    }
    body->state = (void (*)(struct Actor *))hero_a_child_link_partner_fx;
}

/* Body state: steps the motion of hero A's child. Once that motion ends (flag 0x20): clears the
 * partner's partnerLinked bit, plays sound 0x55, sets the child's cc to 0x46 and scale to 0x100,
 * resolves the child's contact with the partner (script 0x0413438C) and counts it, spawns effect
 * 0x7D at the partner's spot when the partner shows its timer or has flags111 bit 1, and goes on
 * to hero_a_child_remove. */
void hero_a_child_link_partner_fx(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct Actor *partner = body->owner;

    step_motion(body_a->child);
    if (((body_a->child)->flags & 0x20) != 0)
    {
        ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 0;
        set_slot_value(0x55, -1);
        ((struct HeroCcBits *)&(body_a->child)->cc)->low = 0x46;
        (body_a->child)->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_a->child, (struct PartnerObj *)partner, 0, 0, 0x0413438C);
        (body_a->child)->count = (body_a->child)->count + 1;
        if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
        {
            /* positions are 24.8 fixed point */
            s32 x = (partner->baseX / 256) + partner->ofsX;
            s32 y = (partner->baseY / 256) + partner->ofsY;

            effect_spawn_at(0x7D, x, y, 0, partner);
        }
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_a_child_remove;
    }
}


/* Plays sound 0xAF; hero B (if active) takes action 2 (0x2054) in sprite mode 1 and starts a new
 * progress over 8 frames (rate 0x4000 / 8), then the state goes on with
 * body_place_at_partner_target. */
void hero_b_anim_and_step_rate8_alt(struct Actor *body)
{
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;

    set_slot_value(0xAF, -1);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2054, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = (void (*)(struct Actor *))body_place_at_partner_target;
}

/* Body state: advances hero B's state stack and steps this body's motion. Once hero B's motion sets
 * flag 0x20: sets slot 0x7D and (when active) sends the body in an arc onto its partner's target
 * position (10 below it), the arc as high as the partner's top plus a bit more for low tops, at
 * speed 0x800. Then flips the sprite, keeps only the low 12 bits of both timers and goes on with
 * body_step_window_d16c0. */
void body_place_at_partner_target(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    state_stack_advance_progress(body_b);
    step_motion(body);
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x7D, -1);
        if (HERO_MODE_ACTIVE(body->mode))
        {
            /* positions are 24.8 fixed point */
            s32 x = (partner->baseX / 256) + partner->ofsX;
            s32 y = (partner->baseY / 256) + partner->ofsY;
            s32 z = (partner->baseZ / 256) + partner->ofsZ - 10;
            s32 arcHeight;
            s32 sq;

            place_targets(body, x, y, z, -1);
            /* the partner's top: its own z offset if it is its object's main body, else its frame's */
            if (partner == (struct Actor *)((u8 *)partner->part + 8))
            {
                arcHeight = partner->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)partner, 0);
                arcHeight = partner->unk47;
            }
            arcHeight += partner->baseZ / 256;
            sq = arcHeight * arcHeight;
            arcHeight = arcHeight + MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x400, (sq / 0x40) + 0x20);
            body->arcHeight = arcHeight;
            set_motion_offsets(body, 0x800);
        }
        ((struct HeroMirrorBits *)&body->sprite->mirror)->flip = 1;
        HERO_WORK(body_a)->timing = HERO_WORK(body_a)->timing & 0xFFF;
        body->paramA8 = 1;
        HERO_WORK(body)->timing = HERO_WORK(body)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))body_step_window_d16c0;
    }
}

/* Hero A follows the step body: copies its progress and rate, sets the body part and pose on the
   A key inside the window, ends the step at its last mark, and when the timer mode is 2 switches
   the heroes' states. Otherwise it finishes the body with a contact effect at the partner. */
void body_step_window_d16c0(struct Actor *body)
{
    struct Actor *hero_a;
    struct Actor *hero_b;
    struct Actor *partner;
    s32 window_start;
    s32 window_start2;
    s32 window_end;
    s32 rate;
    s32 lead_mark;

    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_motion(body);
    HERO_WORK(hero_a)->step = HERO_WORK(body)->step;
    hero_a->motionStart = body->motionStart;
    hero_a->progress = body->progress;
    rate = (s16)hero_a->motionStart;
    lead_mark = rate * 2;
    window_start = rate * 4;
    window_start2 = window_start;
    window_end = rate * 9;

    if (hero_a->progress < window_end)
    {
        ((struct HeroFlagBits *)&hero_a->flags)->active = 0;
    }

    if ((HERO_WORK(hero_a)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a, lead_mark))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(hero_a, hero_b, partner);
        else
            body_speed_100(hero_a, hero_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(hero_a, window_start, window_end))
    {
        set_body_part((struct SpriteObj *)hero_a, 1, 0x18, -0x18, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(1, hero_a, 0x20, -0x20);
            obj_free_parts((struct SpriteObj *)hero_a);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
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

    if (step_reached(hero_a, window_end))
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

    if (hero_a->progress > window_end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    HERO_WORK(hero_a)->timing = (HERO_WORK(hero_a)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(hero_a, hero_b, partner);
    else
        body_speed_100(hero_a, hero_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)hero_a);
    body_set_pose(6, hero_a, 0x20, -0x20);

after_zero:
    {
        s32 timer_mode = HERO_WORK(hero_a)->timing >> 12;

        if (timer_mode != 0 && step_in_window(hero_a, window_start2, window_end) && timer_mode == 2)
        {
            if (HERO_MODE_ACTIVE(body->mode))
                body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))body_step_if_near_hero_a;
            if (HERO_MODE_ACTIVE(hero_a->mode))
                hero_a->state = (void (*)(struct Actor *))hero_a_place_targets_anim5;
            return;
        }
    }

    if (step_reached(body, window_end) && body->paramA8 != 0)
    {
        body->paramA8 = 0;
        if (HERO_MODE_ACTIVE(hero_a->mode))
            hero_a->state = (void (*)(struct Actor *))hero_a_spawn_child_counted;
    }

    if ((body->flags & 0x20) == 0)
        return;

    set_slot_value(0x63, -1);
    ((struct HeroCcBits *)&body->cc)->low = 0x28;
    body->scale = 0x100;
    resolve_contact_action((struct PartnerObj *)body, (struct PartnerObj *)partner, 0, 0, 0x0413428C);
    body->count++;
    if (partner->part->hp > 0 || (partner->part->unk111 & 2) != 0)
    {
        s32 ex = partner->baseX / 256 + partner->ofsX;
        s32 ey = partner->baseY / 256 + partner->ofsY;

        effect_spawn_at(0x6A, ex, ey, 0, partner);
    }
    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))body_finish_object;
}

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

/* Body flags bit set by step_motion / state_stack_advance_progress once the motion has finished. */
#define BODY_FLAG_MOTION_DONE 0x20


/* Hero A jumps onto hero B's head: plays sound 0x2B (set_slot_value queues a sound
 * id/volume), sets A's jump animation, aims its motion at B's target position (0x14 below
 * the offset top) with an arc as high as B plus a little, then continues with
 * hero_a_place_at_child_target, which squashes B as A lands. */
void hero_a_place_at_b_target(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[HERO_SLOT_A];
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
    struct ActorPart *heroB;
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



/* Once hero B's animation has finished, frees hero A's child object, clears slot 0x38, and
 * (when hero B is drawn) starts its stand action 0x2009 in sprite mode 1, then waits in
 * hero_pair_place_both_finish_sprite_alt. */
void hero_b_finish_child_anim9(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        obj_release((struct PoolObj *)body_a->child);
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2009, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_pair_place_both_finish_sprite_alt;
    }
}

/* Waits for hero B's animation to finish: then releases hero A's child, clears slot 0x38, sets B's
 * sprite to action 0x2009 if B is drawn, and moves this body on to hero_pair_place_both_finish_sprite. */
void hero_b_finish_child_anim9_alt(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        obj_release((struct PoolObj *)body_a->child);
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2009, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = (void (*)(struct Actor *))hero_pair_place_both_finish_sprite;
    }
}

/* Hero A's step once its flag 0x20 is set: when it is in a hold or release mode (mode & 6 is 2 or 4), resets
 * its sprite to action 0 with no image override, clears the mirror flip and the sprite mode, then hands
 * this body over to hero_a_step16_when_b_idle. */
void hero_a_anim_reset_mirror(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;

    step_motion(body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            body_a->sprite->flags.bits.mode = 0;
        }
        body->state = (void (*)(struct Actor *))hero_a_step16_when_b_idle;
    }
}
