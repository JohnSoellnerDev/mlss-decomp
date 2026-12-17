#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

/* HeroBody.flags bit step_motion sets when the body has reached its motion target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroBody.timer bits 0-11 count how often the current move has repeated; the upper bits are flags. */
#define HERO_TIMER_COUNT_MASK 0xFFF

extern struct World *gWorld;

extern const u8 gUnk_0800E210[];

/*
 * Moves hero B on toward its motion target, carrying hero A's child along by the same
 * x step. Once B arrives: plays A's action 3 (0x2036), shifts B and A's child 270 px
 * to the right onto the partner's row, then sends B to 8 px right of the partner's
 * target (speed 0x380) and goes on to hero_b_partner_link_fx.
 */
void hero_b_match_partner(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;

    step_motion((struct Actor *)body_b);
    body_a->child->posX += body_b->posX - body_b->targetX;
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 3, 0x2036, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        // 270 px in 8.8 fixed point.
        body_b->posX += 0x10E00;
        body_b->targetX = body_b->posX;
        body_b->targetY = body_b->posY = partner->posY;
        body_a->child->posX += 0x10E00;
        body_a->child->posY = partner->posY;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            place_targets((struct Actor *)body_b, partner->targetX / 0x100 + partner->ofsX + 8,
                          partner->targetY / 0x100 + partner->ofsY, 0, -1);
            set_motion_start((struct Actor *)body_b, 0x380);
        }
        body->state = hero_b_partner_link_fx;
    }
}

/*
 * Moves hero B on toward its motion target, carrying hero A's child along by the same
 * x step. Once B arrives (HERO_FLAG_MOTION_DONE): unlinks the partner, plays sound 0x63,
 * resets B's cc bits and scale, resolves B's contact with the partner and counts it,
 * spawns effect 0x7D at the partner when it still has unkF6 left (or unk111 bit 1),
 * plays B's action 2 (0x2065) and goes on to hero_b_finish_child_anim9.
 */
void hero_b_partner_link_fx(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;

    step_motion((struct Actor *)body_b);
    body_a->child->posX += body_b->posX - body_b->targetX;
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        ((struct HeroDataFlagBits *)&partner->data->flags111)->partnerLinked = 0;
        set_slot_value(0x63, -1); /* plays sound 0x63 */
        ((struct HeroCcBits *)&hero_b->body.cc)->low = 0;
        hero_b->body.scale = 0x100;
        resolve_contact_action((struct PartnerObj *)body_b, (struct PartnerObj *)partner, 0, 0, (s32)(gUnk_0800E210 + 0x1F7C));
        body_b->count++;
        if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
        {
            effect_spawn_at(0x7D, partner->targetX / 0x100 + partner->ofsX,
                            partner->targetY / 0x100 + partner->ofsY, 0, (struct ActorObj *)partner);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 2, 0x2065, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_finish_child_anim9;
    }
}

/* Waits for hero B's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_place_both_finish_sprite_alt(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags & SPRITE_FLAG_ANIM_DONE) != 0)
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

/* Plays sound 0xAF; hero B (if active) takes action 2 (0x2054) in sprite mode 1 and starts a new
 * progress over 8 frames (rate 0x4000 / 8), then the state goes on with
 * hero_pair_place_partner_height. */
void hero_b_anim_and_step_rate8(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    set_slot_value(0xAF, -1);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2054, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = hero_pair_place_partner_height;
}

/*
 * Steps hero B's state stack and this body's motion; once hero B has reached its target: sound 0x7D,
 * and (if active) sends this body jumping (speed 0x800) to 10 px below the partner's top, the jump's
 * height being the partner's top height plus 0x400 / (h * h / 64 + 32). Then faces it the other way,
 * clears both repeat counts and goes on to hero_a_release_body_cf9f4.
 */
void hero_pair_place_partner_height(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;
    s32 height;

    state_stack_advance_progress((struct Actor *)body_b);
    step_motion((struct Actor *)body);
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x7D, -1);
        if (HERO_MODE_ACTIVE(body->mode))
        {
            place_targets((struct Actor *)body, partner->targetX / 0x100 + partner->ofsX,
                          partner->targetY / 0x100 + partner->ofsY,
                          partner->targetZ / 0x100 + partner->ofsZ - 10, -1);
            /* the partner's own top: its offset when it is its data's main body, else its frame's */
            if ((u8 *)partner == (u8 *)partner->data + 8)
            {
                height = partner->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)partner, 0);
                height = partner->unk47;
            }
            height = height + partner->targetZ / 0x100;
            height = height + MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x400, (height * height) / 64 + 32);
            body->height = height;
            set_motion_offsets((struct Actor *)body, 0x800);
        }
        ((struct HeroMirrorBits *)&body->sprite->mirror)->flip = 1;
        body_a->unkAE = body_a->unkAE & HERO_TIMER_COUNT_MASK;
        body->unkA8 = 1;
        body->unkAE = body->unkAE & HERO_TIMER_COUNT_MASK;
        body->state = hero_a_release_body_cf9f4;
    }
}
