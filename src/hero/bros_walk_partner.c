/* Hero A walking toward its partner, then pairing with it, with the active copy and place-on-
 * partner states. */

#include "global.h"
#include "struct/hero_sprite_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/hero_sprite.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/sys.h"
#include "struct/hero_data.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "actor/actor_candidates.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_partner.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "script/slot_values.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "ram_routines.h"
#include "gfx/model_parts.h"
#include "structs.h"
#include "hero/bros_timing.h"
#include "hero/pair_to_partner.h"
#include "hero/hero_inline.h"

extern struct World *gWorld;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit step_motion sets once the body has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* Moves hero A along its motion with hero B carried 0x1E pixels below it. When A arrives: plays
 * sound 0x8E, puts B at A's position, plays action 5 on A and action 3 on B (each if active),
 * spawns effect 0x2F90 0x17 above A and continues with hero_a_active_place_partner_anims. */
void hero_a_active_copy_pos_fx(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion((struct Actor *)body_a);
    body_b->posX = body_a->posX;
    body_b->posY = body_a->posY;
    body_b->posZ = body_a->posZ - (0x1E << 8);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x8E, -1);
        body_b->posX = body_a->posX;
        body_b->posY = body_a->posY;
        body_b->posZ = body_a->posZ;
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 5, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 3, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        effect_spawn_at(0x2F90, body_a->posX / 0x100, body_a->posY / 0x100,
                        body_a->posZ / 0x100 + 0x17, (struct ActorObj *)body_a);
        body->state = hero_a_active_place_partner_anims;
    }
}

/* Once hero A's sprite animation has finished (sprite flags bit 3), sends hero A (if active) to
 * the partner's target plus the partner's offset, plays action 6 on hero A and action 4 on
 * hero B (each if active), clears the top 4 bits of hero A's timer and continues with
 * hero_a_walk_to_partner_then_pair. */
void hero_a_active_place_partner_anims(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s32 target_x;
    s32 target_y;
    s32 target_z;
    s32 x;
    s32 y;
    s32 z;

    if ((body_a->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            target_x = partner->targetX;
            if (target_x < 0)
                target_x += 0xFF;
            x = (target_x >> 8) + partner->ofsX;
            target_y = partner->targetY;
            if (target_y < 0)
                target_y += 0xFF;
            y = (target_y >> 8) + partner->ofsY;
            target_z = partner->targetZ;
            if (target_z < 0)
                target_z += 0xFF;
            z = (target_z >> 8) + partner->ofsZ;
            place_targets((struct Actor *)body_a, x, y, z, -1);
            set_motion_speed_aux((struct Actor *)body_a, 0, 0xC0);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 6, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 4, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body_a->unkAE = body_a->unkAE & 0xFFF;
        body->state = hero_a_walk_to_partner_then_pair;
    }
}

extern struct Sys gSys;

struct WorldFlagsCBits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));
/* HeroBody.flags: set by state_stack_advance_progress once progress passes 0x3FFF */
#define HERO_MOTION_DONE 0x20

/* step_reached written with an early fail exit. */
static inline u32 step_reached_fail(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->step > x)
    {
        r = 0;
        goto fail;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
fail:
    r = 0;
done:
    return r;
}

/* Hero A walks toward its partner, then pairs with it. Each frame it steps A (with flag bit 6 of the
 * world set while it moves), draws both heroes, and watches the key: a press in the window sets A's
 * timer phase (1 = reached the end, 2 = key pressed). A phase above 0 makes A touch its partner
 * through a contact action (effect 0x2E47 or 0x70B) and restarts the walk. B follows A's position. At
 * the full step A gets its end pose (action 7, B action 5) and hands the body on to
 * hero_pair_place_action_both once its motion is done. */
void hero_a_walk_to_partner_then_pair(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 end;
    s32 full_progress;
    s32 rate;
    s32 lead_step_5;
    s32 lead_step_7;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    full_progress = 0x4000;
    lead_step_5 = 0x4000;
    step_motion_scaled((struct Actor *)body_a);
    ((struct WorldFlagsCBits *)&gWorld->flagsC)->bit6 = 1;
    rate = (s16)body_a->handle;
    lead_step_7 = lead_step_5 + rate * -7;
    lead_step_5 += rate * -5;
    end = full_progress + rate * 7;

    if (body_a->progress < end)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((body_a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, lead_step_7))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_50(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, lead_step_5, end))
    {
        set_body_part((struct SpriteObj *)body_a, 1, -0x14, 0x14, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, body_a, -0x2A, 0x14);
            obj_free_parts((struct SpriteObj *)body_a);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, end))
    {
        world_mode_set_bit4();
        body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        goto after_zero;
    }

    if (body_a->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, -0x2A, 0x14);

after_zero:
    {
        s32 timer_mode = body_a->unkAE >> 12;
        u32 contact_action;
        s32 link_result;

        if (timer_mode != 0 && step_in_window(body_a, full_progress, end))
        {
            if (timer_mode > 1)
            {
                contact_action = 0x040A1588;
                ((struct HeroCcBits *)&body_a->cc)->low = 0;
                body_a->scale = 0x100;
            }
            else
            {
                contact_action = 0x040A1488;
                ((struct HeroCcBits *)&body_a->cc)->low = 0;
                body_a->scale = 0x100;
            }
            link_result = resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, contact_action);
            body_a->count++;
            if (!(contact_action & 0x10000) && link_result == 1)
            {
                obj_slot_update((struct Actor *)body_a);
                return;
            }
            if (timer_mode > 1)
                effect_spawn_at(0x2E47, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)partner);
            else
                effect_spawn_at(0x70B, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)partner);
            body_a->unkAE &= 0xFFF;
            ((struct HeroFlagBits *)&body_a->flags)->active = 1;
        }
    }

    body_b->posX = body_a->posX;
    body_b->posY = body_a->posY;
    body_b->posZ = body_a->posZ;
    ((struct WorldFlagsCBits *)&gWorld->flagsC)->bit6 = 0;

    if (step_reached_fail(body_a, lead_step_5))
        set_cur_flags_both(0x40000000);

    if (step_reached(body_a, 0x4000))
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 7, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
    }

    if ((body_a->flags & HERO_MOTION_DONE) != 0)
        body->state = (void (*)(struct HeroBody *))hero_pair_place_action_both;
}

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

/* HeroBody.flags bit: the body's motion (step_motion etc.) has reached its target. */
#define BODY_FLAG_MOTION_DONE 0x20



/* Waits for hero A's animation to end, then sends hero B home in an arc 0x28 above its home target
   and starts B's action 4; plays sound 0x2B and does the same for hero A. */
void hero_pair_place_action_both(void)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *data;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    if ((body_a->sprite->flags & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            // Home position, 8.8 fixed point rounded toward 0.
            data = body_b->data;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            tz = data->targetH;
            if (tz < 0)
                tz += 0xFF;
            z = tz >> 8;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            tz = body_b->targetZ;
            if (tz < 0)
                tz += 0xFF;
            body_b->height = (tz >> 8) + 0x28;
            set_motion_offsets((struct Actor *)body_b, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            start_action_4((struct Actor *)body_b);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->data;
            tx = data->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = tx >> 8;
            ty = data->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = ty >> 8;
            tz = data->targetH;
            if (tz < 0)
                tz += 0xFF;
            z = tz >> 8;
            place_targets((struct Actor *)body_a, x, y, z, -1);
            tz = body_a->targetZ;
            if (tz < 0)
                tz += 0xFF;
            body_a->height = (tz >> 8) + 0x28;
            set_motion_offsets((struct Actor *)body_a, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            start_action_4((struct Actor *)body_a);
        }
    }
}

/*
 * State: once hero B's animation ends, sends B to hero A's target plus A's offsets
 * (0x1E px lower, arc 0x14 above A's target, speed 0x800), starts B's action 5
 * (art 0x2000, or 0x204D when B has a pose) and moves on to hero_b_active_start_step.
 */
void hero_b_active_place_at_a_pose(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    if ((body_b->sprite->flags & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            // A's target, 8.8 fixed point rounded toward 0, plus A's offsets.
            tx = body_a->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + body_a->ofsX;
            ty = body_a->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + body_a->ofsY;
            z = body_a->targetZ;
            if (z < 0)
                z += 0xFF;
            z >>= 8;
            z -= 0x1E;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            tz = body_a->targetZ;
            if (tz < 0)
                tz += 0xFF;
            body_b->height = (tz >> 8) + 0x14;
            set_motion_offsets((struct Actor *)body_b, 0x800);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_active_start_step;
    }
}

/*
 * State: moves hero B until it lands at hero A, then plays effect 0x2F7D at A and sound 0x54,
 * restarts B's progress over 20 frames, starts B's action 2 (art 0x205F) and replays A's current
 * animation (unk21) with A's art and the next palette, then moves on to hero_b_active_hand_over.
 */
void hero_b_active_start_step(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroSprite *sprite_a;

    step_motion((struct Actor *)body_b);
    if ((body_b->flags & BODY_FLAG_MOTION_DONE) != 0)
    {
        effect_spawn_at(0x2F7D, body_a->posX / 0x100, body_a->posY / 0x100,
                        body_a->posZ / 0x100, (struct ActorObj *)body_a);
        set_slot_value(0x54, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        sprite_a = body_a->sprite;
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x205F, sprite_a->unk23);
        // A's art (unk16) with the low nibble of unk1E plus one in bits 12-15.
        sprite_set_action((struct SpriteObj *)body_a, sprite_a->unk21,
                          sprite_a->unk16 | (((((u32)sprite_a->unk1E) << 28) >> 16) + 0x1000),
                          sprite_a->unk23);
        body->state = (void (*)(struct HeroBody *))hero_b_active_hand_over;
    }
}

/*
 * State: sets world mode bits 6-7 and moves hero A toward its target (held back by
 * rate * frame / 128 when hero B's target lies left of A's). Once A crosses B's target X,
 * snaps A onto B's target, starts A's action 8 (art 0x2030), restarts A's progress over
 * 8 frames and moves on to hero_a_active_follow_b.
 */
void hero_a_snap_to_b_target(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    s32 holdBack;

    {
        u8 mode_bits = gWorld->mode.byte;

        gWorld->mode.byte = mode_bits | 0xC0;
    }
    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    if (body_b->targetX < body_a->targetX)
    {
        u16 *progress = &body_a->progress;

        holdBack = (s16)body_a->handle * (s16)body_a->frame;
        if (holdBack < 0)
            holdBack += 0x7F;
        *progress -= holdBack >> 7;
    }
    step_motion((struct Actor *)body_a);
    // A's position and its target are no longer on the same side of B's target X.
    if ((body_a->posX - body_b->targetX) * (body_a->targetX - body_b->targetX) <= 0)
    {
        body_a->posX = body_b->targetX;
        body_a->posY = body_b->targetY;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_follow_b;
    }
}

/*
 * State: advances hero A's motion; once it arrives, sends A to hero B's target
 * plus B's offsets (8 px lower, arc 0x20 above A's new target, speed 0x300),
 * starts B's action 6 (art 0x205F) and moves on to hero_pair_follow_step.
 */
void hero_a_active_follow_b(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((hero_a->body.flags & BODY_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            // B's target, 8.8 fixed point rounded toward 0, plus B's offsets.
            tx = body_b->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + body_b->ofsX;
            ty = body_b->targetY;
            if (ty < 0)
                ty += 0xFF;
            y = (ty >> 8) + body_b->ofsY;
            z = body_b->targetZ;
            if (z < 0)
                z += 0xFF;
            z >>= 8;
            z += body_b->ofsZ;
            place_targets((struct Actor *)body_a, x, y, z - 8, -1);
            tz = body_a->targetZ;
            if (tz < 0)
                tz += 0xFF;
            body_a->height = (tz >> 8) + 0x20;
            set_motion_offsets((struct Actor *)body_a, 0x300);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 6, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body_a->unkAE = body_a->unkAE & 0xFFF;
        body->state = hero_pair_follow_step;
    }
}


/* Hero A follows the partner: hero B's sprite scale from hero A's height, frame and layer values
   at the marks of the step, hero B's pose on the keys, then hero A is placed on the partner. */
void hero_pair_follow_step(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 zLimit;
    s32 rate;
    s32 leadStep;
    s32 nearMark;
    s32 stepNear;
    s32 stepEnd;
    s32 height;
    u32 modeBits;
    u32 modeB;

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    step_motion((struct Actor *)body_a);

    zLimit = body_b->ofsZ - 0xC;
    if (body_a->posZ / 0x100 < zLimit)
    {
        if ((s16)body_b->sprite->scale == 0x100)
            set_slot_value(0x7C, -1);
        body_b->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body_a->posZ, zLimit);
    }

    rate = (s16)body_a->handle;
    leadStep = -(rate << 3) + 0x4000;
    nearMark = 0x4000 - rate * 6;
    stepNear = nearMark;
    stepEnd = rate * 4 + 0x4000;
    if (body_a->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }

    if ((body_a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, leadStep))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_20(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, stepNear, stepEnd))
    {
        set_body_part((struct SpriteObj *)body_b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, body_b, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)body_b);
            world_mode_set_bit5();
            if ((gWorld->mode.bits.m2 & ~2) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(body_a, body_b, partner);
                else
                    body_speed_100(body_a, body_b, partner);
                display_flush();
            }
            body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((body_a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, stepEnd))
    {
        world_mode_set_bit5();
        body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            body_speed_100(body_a, body_b, partner);
        else
            body_speed_100(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_b);
        goto after_zero;
    }

    if (body_a->progress > stepEnd)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(body_a, body_b, partner);
    else
        body_speed_100(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_b);
    body_set_pose(6, body_b, 0x2E, 0);

after_zero:
    {
        s32 timerMode = body_a->unkAE >> 12;
        if (timerMode != 0 && step_in_window(body_a, nearMark, stepEnd) && timerMode > 1)
        {
            void (*fn)(struct HeroBody *);

            body_a->unkAE &= 0xFFF;
            fn = hero_a_on_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((body_a->flags & 0x20) == 0)
        return;

    set_slot_value(0x30, -1);
    modeBits = body_a->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        place_targets((struct Actor *)body_a, partner->targetX / 0x100 + partner->ofsX - 8, partner->targetY / 0x100 + partner->ofsY,
                      partner->targetZ / 0x100 + partner->ofsZ - 8, -1);
        if (partner == &((struct Hero *)partner->data)->body)
            height = partner->ofsZ;
        else
        {
            find_frame_entry((struct FrameObj *)partner, 0);
            height = partner->unk47;
        }
        height += partner->targetZ / 0x100;
        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x1000, height * height / 0x40 + 0x40);
        body_a->height = height;
        set_motion_offsets((struct Actor *)body_a, 0x600);
    }
    modeBits = body_a->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 0xC, 0x2000, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    modeB = body_b->mode & 6;
    if (modeB == 2 || modeB == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 7, 0x205F, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body->state = hero_a_link_to_partner_fx;
}

/* HeroBody.flags bit: the body's motion/progress step has finished. */
#define HERO_FLAG_PROGRESS_DONE 0x20



/* Steps hero A's motion while hero B's sprite grows back to full size (0x10 a frame); once A's motion is
   done, sets both heroes' poses and resolves A's contact with this body's partner. If that hands A over
   (result 1) A's slot is updated and this state ends; otherwise an effect plays on the partner when it
   needs one, A gets its next rate and the sequence goes on in hero_a_active_set_targets. */
void hero_a_link_to_partner_fx(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;
    s32 scale;
    s32 result;

    step_motion((struct Actor *)body_a);
    scale = body_b->sprite->scale;
    if ((s16)body_b->sprite->scale <= 0xFF)
    {
        body_b->sprite->scale = scale + 0x10;
        if ((s16)body_b->sprite->scale > 0x100)
            body_b->sprite->scale = 0x100;
    }
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x63, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xC, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        ((struct HeroCcBits *)&body_a->cc)->low = 0;
        body_a->scale = 0x100;
        result = resolve_contact_action((struct PartnerObj *)body_a, (struct PartnerObj *)partner, 0, 0, 0x040A1688);
        body_a->count++;
        if (result == 1)
        {
            obj_slot_update((struct Actor *)body_a);
            return;
        }
        if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
        {
            s32 x;
            s32 y;
            s32 z;
            u32 effectId;

            x = (partner->targetX / 0x100) + partner->ofsX;
            y = (partner->targetY / 0x100) + partner->ofsY;
            z = (partner->targetZ / 0x100) + partner->ofsZ;
            effectId = 0x70B;
            effect_spawn_at(effectId, x, y, z, (struct ActorObj *)partner);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_set_targets;
    }
}

/* Steps hero A's progress; once it is done, plays sound slot 0x30 and, while A is active on the field,
   sends A to 0x3C pixels left of its own target point, 0x28 above its target height, with motion
   offsets 0x500, and puts it in pose 0xB (animation 0x2000). The sequence goes on in
   hero_a_active_fx_mirror. */
void hero_a_active_set_targets(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x30, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            place_targets((struct Actor *)body_a,
                          (body_a->targetX / 0x100) + body_a->ofsX - 0x3C,
                          (body_a->targetY / 0x100) + body_a->ofsY, 0, -1);
            body_a->height = (body_a->targetZ / 0x100) + 0x28;
            set_motion_offsets((struct Actor *)body_a, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0xB, 0x2000, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_a_active_fx_mirror;
    }
}

/* Steps hero A's motion; once it is done, plays sound slot 0x2E and effect 0x1E at A, puts A (while it
   is active on the field) in pose 8 (animation 0x2034), mirrors A's sprite and goes on in
   hero_pair_place_finish_sprite. */
void hero_a_active_fx_mirror(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        effect_spawn_at(0x1E, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 1;
        body->state = hero_pair_place_finish_sprite;
    }
}

/* Waits for hero A's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_place_finish_sprite(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = world->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 flip;

    if ((body_a->sprite->flags & SPRITE_FLAG_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            data = body_b->data;
            place_targets((struct Actor *)body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                flip = 0;
                span = &body_b->span;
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
            data = body_a->data;
            place_targets((struct Actor *)body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                flip = 0;
                span = &body_a->span;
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

/* Starts hero A's jump onto this body's partner: plays sound 0x62 and effect 0x2F9E at A, sends A
   in an arc to just above the partner's top (the higher the target, the higher the arc), and puts A
   in its jump pose and B in its watching pose. Goes on in hero_a_active_step_12. */
void hero_a_on_partner(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;
    s32 arcHeight;

    set_slot_value(0x62, -1);
    effect_spawn_at(0x2F9E, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct ActorObj *)body_a);
    if (HERO_MODE_ACTIVE(hero_a->body.mode))
    {
        place_targets((struct Actor *)body_a,
                      (partner->targetX / 0x100) + partner->ofsX,
                      (partner->targetY / 0x100) + partner->ofsY,
                      (partner->targetZ / 0x100) + partner->ofsZ + 0x3C, -1);
        // The partner's top: its own z offset if it is its object's main body, else its frame's.
        if (partner == (struct HeroBody *)((u8 *)partner->data + 8))
        {
            arcHeight = partner->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)partner, 0);
            arcHeight = partner->unk47;
        }
        arcHeight += partner->targetZ / 0x100;
        arcHeight += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x1000, (arcHeight * arcHeight) / 0x40 + 0x40);
        body_a->height = arcHeight;
        set_motion_offsets((struct Actor *)body_a, 0x600);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 9, 0x2030, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 7, 0x205F, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body->state = hero_a_active_step_12;
}

/* Steps hero A's jump arc onto the partner (started by hero_a_on_partner) while hero B's sprite grows back to
   full size (0x10 a frame). Once A lands, puts it in its landing pose, starts its next progress at rate
   0x4000 / 12 and goes on in hero_a_active_follow_b_aux. */
void hero_a_active_step_12(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    s32 scale;

    step_motion((struct Actor *)body_a);
    scale = body_b->sprite->scale;
    if ((s16)body_b->sprite->scale <= 0xFF)
    {
        body_b->sprite->scale = scale + 0x10;
        if ((s16)body_b->sprite->scale > 0x100)
            body_b->sprite->scale = 0x100;
    }
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 3, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xC);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_follow_b_aux;
    }
}

/* Once hero A's progress is done (12 frames, started by hero_a_active_step_12), A (if active) moves
   from rest, speeding up by 0xCC a frame, to 4 px below this body's partner's target position plus
   its offsets, and this body goes on in hero_a_step_threshold_c16c. */
void hero_a_active_follow_b_aux(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *partner = body->partner;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            place_targets((struct Actor *)body_a,
                          (partner->targetX / 0x100) + partner->ofsX,
                          (partner->targetY / 0x100) + partner->ofsY,
                          (partner->targetZ / 0x100) + partner->ofsZ - 4, -1);
            set_motion_speed_aux((struct Actor *)body_a, 0, 0xCC); /* start speed 0, acceleration 0xCC */
        }
        body_a->unkAE &= 0xFFF;
        body->state = hero_a_step_threshold_c16c;
    }
}




struct StepFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
} __attribute__((packed));

struct StepSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
} __attribute__((packed));


/* Reset the contact bits and scale, then start the contact action on the partner. */
static inline s32 link_partner(struct HeroBody *a, struct HeroBody *partner, u32 cb)
{
    ((struct StepCcBits *)&a->cc)->low = 0;
    a->scale = 0x100;
    return resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)partner, 0, 0, cb);
}

/* Hero A step marks: frame values before the end of the step, a pose on the A key in the window,
   timer mode 1/2 at the end or on A/B, then the contact action with the partner and the next state. */
void hero_a_step_threshold_c16c(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead6;
    s32 lead4;
    u32 linkCb;
    s32 linked;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    stepEnd = 0x4000;
    stepStart = 0x4000;
    step_motion_scaled((struct Actor *)heroA);
    rate = (s16)heroA->handle;
    lead6 = stepEnd - (((rate << 1) + rate) << 1);
    lead4 = stepEnd - (rate << 2);
    stepEnd += rate << 1;

    if (heroA->progress < stepEnd)
        ((struct StepFlagBits *)&heroA->flags)->active = 0;

    if ((heroA->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lead6))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, lead4, stepEnd))
    {
        set_body_part((struct SpriteObj *)heroA, 1, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, heroA, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(heroA, heroB, partner);
                else
                    body_speed_100(heroA, heroB, partner);
                display_flush();
            }
            heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((heroA->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepEnd))
    {
        world_mode_set_bit4();
        heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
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
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, 0x2E, 0);

after_zero:
    {
        s32 tmode = heroA->unkAE >> 12;

        if (tmode != 0 && step_in_window(heroA, stepStart, stepEnd))
        {
            if (tmode > 1)
            {
                linkCb = 0x040B1888;
                linked = link_partner(heroA, partner, linkCb);
            }
            else
            {
                linkCb = 0x040B1788;
                linked = link_partner(heroA, partner, linkCb);
            }
            heroA->count++;
            if (!(linkCb & 0x10000) && linked == 1)
            {
                obj_slot_update((struct Actor *)heroA);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E47, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct ActorObj *)partner);
            else
                effect_spawn_at(0x70B, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct ActorObj *)partner);
            heroA->unkAE &= 0xFFF;
            ((struct StepFlagBits *)&heroA->flags)->active = 1;
        }
    }

    if (((struct StepFlagBits *)&heroA->flags)->active == 0)
        return;
    effect_spawn_at(0x2FF9, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct ActorObj *)heroA);
    if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroA, 0xB, 0x2030, 0);
        ((struct StepSpriteBits *)&heroA->sprite->flags)->mode = 0;
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0, 0x204D, 0);
        ((struct StepSpriteBits *)&heroB->sprite->flags)->mode = 0;
    }
    body->state = hero_a_sprite_set_targets;
}

/* State: once hero A's animation ends, plays sound 0x2B (set_slot_value queues a song) and, while A
   is on the field, starts an arcing jump to 60 pixels left of where it stands plus its own offset
   (ofsX, ofsY), at height 0, peaking 40 pixels above its current height (speed 0x500), with
   action 0xA (art 0x2030) in sprite mode 0. The jump goes on in hero_a_step_stage_fx. */
void hero_a_sprite_set_targets(struct HeroBody *body)
{
    struct Hero *heroA = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *bodyA = &heroA->body;

    if ((bodyA->sprite->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        if ((heroA->body.mode & 6) == 2 || (heroA->body.mode & 6) == 4)
        {
            place_targets((struct Actor *)bodyA,
                          (bodyA->targetX / 0x100) + bodyA->ofsX - 60,
                          (bodyA->targetY / 0x100) + bodyA->ofsY, 0, -1);
            bodyA->height = (bodyA->targetZ / 0x100) + 40; /* the arc's peak */
            set_motion_offsets((struct Actor *)bodyA, 0x500);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)bodyA, 0xA, 0x2030, 0);
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        body->state = hero_a_step_stage_fx;
    }
}

/* One frame of hero A's arcing move that hero_a_sprite_set_targets starts: moves the hero, switches
   its sprite to action 9 a third of the way and to action 3 two thirds of the way, and once it has
   arrived (flags bit 5) clears slot 0x2E, spawns effect 0x1E at the hero, sets action 8 and hands
   over to active_targets_hero_pair_place_finish_b. The sprite actions only apply while the hero's
   mode is 2 or 4 (bits 1-2). */
void hero_a_step_stage_fx(struct HeroBody *body)
{
    struct HeroBody *heroA;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    step_motion((struct Actor *)heroA);
    if (step_reached(heroA, 0x1555)) /* a third of 0x4000 */
    {
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 9, 0x2030, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        }
    }
    if (step_reached(heroA, 0x2AAA)) /* two thirds */
    {
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 3, 0x2030, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        }
    }
    if (heroA->flags & 0x20)
    {
        set_slot_value(0x2E, -1);
        effect_spawn_at(0x1E, heroA->posX / 0x100, heroA->posY / 0x100, heroA->posZ / 0x100, (struct ActorObj *)heroA);
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 8, 0x2034, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 1;
        }
        body->state = active_targets_hero_pair_place_finish_b;
    }
}

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8
extern u8 *gParty;



/*
 * Once hero A's animation has finished (sound 0x53), sends hero B and then hero A back to
 * their home positions (data->target) at speed 0x400, each in its standing pose (0x2002, or
 * 0x204F when it has a pose index) facing the way its span says, and leaves both waiting in
 * enter_finish_rebuild for the walk to end.
 */
void active_targets_hero_pair_place_finish_b(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = world->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    struct HeroSpan *span;
    s32 flip;

    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            data = body_b->data;
            place_targets((struct Actor *)body_b, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                flip = 0;
                span = &body_b->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            enter_finish_rebuild((struct Actor *)body_b);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->data;
            place_targets((struct Actor *)body_a, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                flip = 0;
                span = &body_a->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            enter_finish_rebuild((struct Actor *)body_a);
        }
    }
}

/* Advances hero B's motion. When that motion has finished (flags 0x20), hero A is handed over to
 * hero_a_active_copy_pos_fx if it is drawn (active), and hero B's state is cleared. */
void hero_b_active_hand_over(void)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
            body_a->state = hero_a_active_copy_pos_fx;
        body_b->state = 0;
    }
}

/* Ready step of hero A's chain: when hero B is in a pose-animation mode (mode bits 1-2 are 1 or 2,
   i.e. mode & 6 is 2 or 4), B switches to hero_b_pose_anim; then this body goes to its no-op state. */
void hero_b_ready_chain(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        body_b->state = hero_b_pose_anim;
    body->state = noop_state_080acec0;
}

/* Steps hero B's body. Once its progress passes 0x1FFF, plays sound 0x53; when
 * the body is in mode 2 or 4, switches its sprite to action 1 (0x205F) and sets
 * the sprite's flag bit 4, then returns the body to state 0. */
void hero_b_progress_end(void)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    step_motion((struct Actor *)body_b);
    if (hero_b->body.progress > 0x1FFF)
    {
        set_slot_value(0x53, -1);
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 1, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        ((struct HeroSpriteFlag4Bits *)&body_b->sprite->flags)->bit4 = 1;
        body_b->state = 0;
    }
}

/* Hero A's step: once its body has flag 0x20 set, a body in an active state (mode & 6 is 2 or 4)
 * drops back to action 0 with no mirror and mode 0, then the caller moves to hero_a_step_16_b_idle_alt. */
void hero_a_active_clear_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;

    step_motion((struct Actor *)body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_a_step_16_b_idle_alt;
    }
}

/* Hero B is drawn in its pose: restart its pose animation (image 0x2000, or 0x204D when it has
 * a pose index), set the sprite's mode to 1, and hand hero A's body over to place-at-pose. */
void hero_b_pose_anim(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;

    if (HERO_MODE_ACTIVE(hero_b->body.mode))
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_b, 4, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 4, 0x204D, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body->state = hero_b_active_place_at_a_pose;
}

/* Empty hero state: does nothing. */
void noop_state_080acec0(struct HeroBody *body)
{
}

/*
 * Starts a hero pair in the current pose. Takes the pose's value from the party record (the
 * party entry for poseIndex), gives both heroes A and B the partner's pointer and anim, clears
 * their counters and sets their frame to 0x100, then moves the body to hero_b_on_object and
 * schedules the partner's pose task. Returns 1.
 */
u32 pair_start_pose(struct HeroBody *body)
{
    struct HeroData *data;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    void *anim;
    s32 poseIndex;
    u8 *partyRecord;
    struct World *world;
    u8 **party = &gParty;

    data = body->data;
    poseIndex = data->poseIndex;
    partyRecord = *party - (poseIndex * 60 + 0x3C);
    data->poseValue = *(u16 *)(partyRecord + 0x2A);
    world = gWorld;
    body_a = &world->slots[HERO_SLOT_A]->body;
    body_b = &world->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    body_b->partner = partner;
    body_a->partner = partner;
    anim = body->anim;
    body_b->anim = anim;
    body_a->anim = anim;
    partner->unk50 = 0;
    body_b->unk50 = 0;
    body_a->unk50 = 0;
    partner->frame = 0x100;
    body_b->frame = 0x100;
    body_a->frame = 0x100;
    body->state = hero_b_on_object;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

/*
 * Hero state: the heroes reached the tracked object. Copies two party flags
 * (bit 13 and bit 31 of the party word at +8) into the top two bits of the
 * world's mode byte and clears slot 0x53. Each hero whose mode is 2 or 4 is
 * sent to a spot below the tracked object (hero B at +0x50, hero A at +0x28
 * in X, both +0x6E in Y), plays action 0x2002 (no pose) or 0x204F and faces
 * along its span; hero B then drops its state and rebuilds. This body then
 * waits in hero_a_stop_anim.
 */
void hero_b_on_object(struct HeroBody *body)
{
    struct World *world;
    struct HeroBody *bodyA;
    struct HeroBody *bodyB;
    s16 *span;
    u32 fieldLow;
    u32 fieldHigh;
    u8 flagBit13;
    u32 flagBit31;
    u32 modeBits;

    gWorld->unk0E = 1;
    world = gWorld;
    flagBit13 = ((*(u32 *)(gParty + 8) << 14) >> 27) & 1;
    fieldLow = gParty[0xB] >> 6;
    fieldHigh = gParty[0xC];
    flagBit31 = ((((fieldHigh & 0xF) << 2) | fieldLow) >> 1) & 1;
    modeBits = (flagBit13 + (flagBit31 << 1)) << 6;
    world->mode.byte = (world->mode.byte & 0x3F) | modeBits;
    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    bodyB = &gWorld->slots[HERO_SLOT_B]->body;
    set_slot_value(0x53, -1);

    /* hero B: walk to the object, play the arrive action and rebuild */
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        place_targets((struct Actor *)bodyB, (s16)obj_last_x(tracked_obj()) + 0x50, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start((struct Actor *)bodyB, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        if (bodyB->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = (s16 *)&bodyB->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(bodyB->mode))
    {
        bodyB->state = 0;
        enter_finish_rebuild((struct Actor *)bodyB);
    }

    /* hero A: walk to the object and play the arrive action */
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        place_targets((struct Actor *)bodyA, (s16)obj_last_x(tracked_obj()) + 0x28, (s16)obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start((struct Actor *)bodyA, 0x200);
    }
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        if (bodyA->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = (s16 *)&bodyA->span)[0] >= span[1];
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
    }
    body->state = hero_a_stop_anim;
}
