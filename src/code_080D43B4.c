#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/key_state.h"
#include "struct/draw_node.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;
extern u8 *gParty;
extern struct KeyState gSys;

void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void obj_release(void *obj);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void enter_finish_rebuild(struct HeroBody *body);
void set_motion_start(struct HeroBody *body, u32 speed);
void state_stack_advance_progress(struct HeroBody *body);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);

void hero_b_link_partner_step16(struct HeroBody *body);
void hero_pair_place_both_finish_adv(struct HeroBody *body);
void hero_b_place_at_a_height(struct HeroBody *body);
void hero_b_step_keys_d4a18(struct HeroBody *body);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void set_motion_offsets(struct HeroBody *body, u32 offsets);

/* Hero pair state: steps hero B's motion and, once it has finished (flag 0x20), gives hero A action
   0x2037 and hero B action 0x2055, sends hero B (speed 0x200) to 10 pixels left of the partner's
   target position plus its offset, and moves on to hero_b_link_partner_step16. */
void hero_pair_anim_place_b_at_partner(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s32 x;
    s32 y;

    step_motion(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action(body_a, 0, 0x2037, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action(body_b, 4, 0x2055, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            /* partner's target position is 8.8 fixed point */
            x = partner->targetX / 0x100 + partner->ofsX - 10;
            y = partner->targetY / 0x100 + partner->ofsY;
            place_targets(body_b, x, y, 0, -1);
            set_motion_start(body_b, 0x200);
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
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    struct HeroData *data;
    s32 fixedX;
    s32 fixedY;
    s32 x;
    s32 y;

    step_motion(body_b);
    body_a->posX += body_b->posX - body_b->targetX;
    body_a->posY += body_b->posY - body_b->targetY;
    body_a->posZ += body_b->posZ - body_b->targetZ;
    if ((hero_b->body.flags & 0x20) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action(body_b, partner, 0, 0, 0x0801808D);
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
            effect_spawn_at(0x6C4, x, y, 0, partner);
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
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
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

    state_stack_advance_progress(body_b);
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
            place_targets(body_a, x, y, h, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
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
            enter_finish_rebuild(body_a);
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
            place_targets(body_b, x, y, h, -1);
            set_motion_start(body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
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
            enter_finish_rebuild(body_b);
        }
    }
}

/* Last step of hero B's child alignment: releases the child's own child, copies hero B's position onto its
   child, switches hero B to action 1 (0x2066) when its mode is 2 or 4, switches the child to action 1 (0x2095)
   if it has one, and moves on to hero_b_place_at_a_height. */
void hero_b_child_align_finish(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    obj_release(body_b->child->child);
    body_b->child->posX = body_b->posX;
    body_b->child->posY = body_b->posY;
    body_b->child->posZ = body_b->posZ;
    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
    {
        sprite_set_action(body_b, 1, 0x2066, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (body_b->child != 0)
    {
        sprite_set_action(body_b->child, 1, 0x2095, 0);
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
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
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
            sprite_set_action(body_b, 2, 0x2066, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        if (body_b->child != 0)
        {
            sprite_set_action(body_b->child, 2, 0x2095, 0);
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
            place_targets(body_b, x, y, z, -1);
            if ((u8 *)body_a == (u8 *)body_a->data + 8)
                height = body_a->ofsZ;
            else
            {
                find_frame_entry(body_a, 0);
                height = body_a->unk47;
            }
            fixedZ = body_a->targetZ;
            if (fixedZ < 0)
                fixedZ += 0xFF;
            height = height + (fixedZ >> 8);
            height = height + MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x400, (height * height) / 64 + 0x20);
            body_b->height = height;
            set_motion_offsets(body_b, 0x400);
        }
        body_b->unkAE = body_b->unkAE & 0xFFF;
        body->state = hero_b_step_keys_d4a18;
    }
}
