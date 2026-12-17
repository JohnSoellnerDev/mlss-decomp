#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit set once the sprite's current animation has played out. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.flags bit step_motion sets when the body has reached its motion target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

extern struct World *gWorld;

extern const u8 gUnk_0800E210[];

/* Hero B moves toward its target, carrying hero A's child along in X. On arrival an active hero A
 * starts action 3 (0x2036); hero B and hero A's child jump 0x10E pixels to the right and onto the
 * partner's Y, an active hero B walks to 8 pixels right of the partner's target point (speed
 * 0x380), and the state moves on to hero_b_active_link_partner_anchor. */
void hero_b_child_follow_partner(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->owner;

    step_motion((struct Actor *)body_b);
    body_a->child->posX += body_b->posX - body_b->baseX;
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
        body_a->child->posX += 0x10E00;
        body_a->child->posY = partner->posY;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, partner->baseX / 0x100 + partner->ofsX + 8,
                          partner->baseY / 0x100 + partner->ofsY, 0, -1);
            set_motion_start((struct Actor *)body_b, 0x380);
        }
        body->state = hero_b_active_link_partner_anchor;
    }
}

/* Hero B moves toward its target, carrying hero A's child along in X. On arrival (flag 0x20) it
 * plays sound 0x55, resets its scale, resolves the contact with its partner and, while the
 * partner is shown or linked (data bit 1 of unk111), spawns effect 0x7D at the partner's target
 * point. An active hero B then starts action 2 (0x2065), and the state moves on to
 * hero_b_finish_child_anim9_alt. */
void hero_b_active_link_partner_anchor(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->owner;

    step_motion((struct Actor *)body_b);
    body_a->child->posX += body_b->posX - body_b->baseX;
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
                            partner->baseY / 0x100 + partner->ofsY, 0, (struct Actor *)partner);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 2, 0x2065, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_b_finish_child_anim9_alt;
    }
}

/*
 * Hero pair state: once hero B's sprite animation has played out, plays sound 0x53 and sends hero B
 * and then hero A (each only while active) to the rest position in its data (8.8 fixed point, speed
 * 0x400), gives it the standing action, faces it along its move, clears its sprite mode and hands
 * it to enter_finish_rebuild.
 */
void hero_pair_place_both_finish_sprite(struct HeroBody *body)
{
    struct HeroBody *bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *bodyB = &gWorld->slots[HERO_SLOT_B]->body;

    if ((bodyB->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            place_targets((struct Actor *)bodyB, bodyB->part->targetX / 0x100, bodyB->part->targetY / 0x100,
                          bodyB->part->targetH / 0x100, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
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
            enter_finish_rebuild((struct Actor *)bodyB);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            place_targets((struct Actor *)bodyA, bodyA->part->targetX / 0x100, bodyA->part->targetY / 0x100,
                          bodyA->part->targetH / 0x100, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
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
            enter_finish_rebuild((struct Actor *)bodyA);
        }
    }
}

/* Hero A spawns a linked child object just in front of it and links its partner; the child,
 * hero A and hero B start their actions, A's child flies to hero B, then A waits in
 * hero_a_child_window_eb9c. */
void hero_a_spawn_linked_child(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->owner;
    struct HeroBody *child;
    struct HeroBody *aChild;
    u16 height;

    ((struct HeroDataFlagBits *)&partner->part->unk111)->partnerLinked = 1;
    body_a->paramA0 = body_a->paramA0 - 1;
    child = (struct HeroBody *)obj_spawn_linked((struct PoolObj *)body_a, 0, (struct PoolObj *)0);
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
        place_targets((struct Actor *)body_a->child, body_b->baseX / 0x100 + body_b->ofsX + 6,
                      body_b->baseY / 0x100 + body_b->ofsY, 0xC, -1);
        aChild = body_a->child;
        height = 0x64;
        aChild->arcHeight = height;
        set_motion_offsets((struct Actor *)body_a->child, 0x400);
    }
    HERO_WORK(body_a->child)->timing = HERO_WORK(body_a->child)->timing & 0xFFF;
    body->state = hero_a_child_window_eb9c;
}
