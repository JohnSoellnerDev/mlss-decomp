/* Pair arrival: hero B walks in beside its partner, hero A jumps onto B's head and both heroes
 * settle. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/sys.h"
#include "struct/hero_span.h"
#include "ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_arrive.h"
#include "hero/place_actions.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"

extern struct Sys gSys;

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.flags bit 5: the body's motion has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

extern struct World *gWorld;
extern u8 *gParty;



/* Where on the jump's arc (in progress units, 0x4000 = landing) the mark at total out of dist is. */
static inline s32 arc_mark(s32 dist, s32 total)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(total << 14, dist);
}

/* step_reached without the clamps, for a mark already in range. */
static inline u32 step_reached_at(struct HeroBody *a, s32 x)
{
    register u32 r asm("r1");
    s32 t;

    if (HERO_WORK(a)->step <= x)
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

/* Party record flags at +0x44: five 6-bit flag sets from bit 12 of the word; the fourth one
   straddles the two words. */
struct PartyFlags44
{
    u8 filler0[0x44];
    u32 unk44 : 12;
    u32 set0 : 6;
    u32 set1 : 6;
    u32 set2 : 6;
    u32 set3 : 6 __attribute__((packed));
    u32 set4 : 6;
};

/* Hero pair start: the pair takes the pose value from its party record, shares the body's partner, anim and frame speed, zeroes the counts, then moves to hero_pair_place_offset and schedules the pose task. */
u32 pair_arrive_hero_pair_start_b(struct HeroBody *body)
{
    struct ActorPart *data;
    u8 *poseRecord;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    const u8 *anim;

    poseRecord = gParty - ((((body->part->slot << 4) - body->part->slot) << 2) + 0x3C);
    data = body->part;
    data->damageScale = *(u16 *)(poseRecord + 0x2A);
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    body_b->owner = partner;
    body_a->owner = partner;
    anim = body->anim;
    body_b->anim = (void *)anim;
    body_a->anim = (void *)anim;
    partner->unk50 = 0;
    body_b->unk50 = 0;
    body_a->unk50 = 0;
    partner->motionSpeed = 0x100;
    body_b->motionSpeed = 0x100;
    body_a->motionSpeed = 0x100;
    body->state = hero_pair_place_offset;
    body_b->count = 0;
    body_a->count = 0;
    schedule_pose_task((struct Actor *)partner);
    return 1;
}

/* Sets up both heroes after a pair placement: flags the party bits into the world mode, places
 * each hero that is in a placed state at its target (heroA offset +8/+16, heroB offset -20/-16),
 * starts its motion, picks the stand or pose animation and mirror flag, then hands heroB to its
 * stop-animation state. */
void hero_pair_place_offset(struct HeroBody *body)
{
    struct World *world;
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct ActorPart *data;
    s16 *span;
    s32 x;
    s32 y;
    s32 z;
    u8 set0_bit;
    u32 set3_bit;
    u32 mode_bits;

    gWorld->unk0E = 4;
    world = gWorld;
    set0_bit = ((struct PartyFlags44 *)gParty)->set0 & 1;
    set3_bit = ((struct PartyFlags44 *)gParty)->set3 & 1;
    mode_bits = (set0_bit + (set3_bit << 1)) << 6;
    world->mode.byte = (world->mode.byte & 0x3F) | mode_bits;

    hero_a = gWorld->slots[HERO_SLOT_A];
    body_a = &hero_a->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    set_slot_value(0x53, -1);

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        data = body_a->part;
        x = data->targetX / 0x100 + 8;
        y = data->targetY / 0x100 + 0x10;
        z = data->targetH / 0x100;
        place_targets((struct Actor *)body_a, x, y, z, -1);
        set_motion_start((struct Actor *)body_a, 0x300);
    }

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        if (body_a->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &HERO_WORK(body_a)->span.a)[0] >= span[1];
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
        x = data->targetX / 0x100 - 0x14;
        y = data->targetY / 0x100 - 0x10;
        z = data->targetH / 0x100;
        place_targets((struct Actor *)body_b, x, y, z, -1);
        set_motion_start((struct Actor *)body_b, 0x400);
    }

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        if (body_b->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2002, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x204F, 0);
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &HERO_WORK(body_b)->span.a)[0] >= span[1];
        body_b->sprite->flags.bits.mode = 0;
    }

    body->state = hero_b_stop_anim;
}

/* Step 16 of hero B's sequence: once hero A has no state set (state 0), B's drawn body gets a new rate of 0x4000 / 0x10
   and progress 0, its motion-done flag is cleared, and B moves on to hero_b_advance_anim. */
void hero_b_begin_step_16(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    s32 a_state = (s32)body_a->state;

    if (a_state == 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_b->progress = a_state;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_b_advance_anim;
    }
}

/* Once hero B's sprite has finished its animation: sets B's standing animation (0x2000 if its data has no
   pose, else 0x204D) when B is on the field or in mode 4, then moves on to hero_b_go_to_a_target. */
void hero_b_anim_on_sprite(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 4, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 4, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_b_go_to_a_target;
    }
}

/* Once hero B's animation is done: plays sound 0x2B and sends B in a jump (action 5) at height 0x40
 * to hero A's target plus A's offset, then waits in hero_b_step_window_4008. */
void hero_b_go_to_a_target(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    s32 x;
    s32 y;
    u16 jumpHeight;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            x = body_a->baseX / 0x100 + body_a->ofsX;
            y = body_a->baseY / 0x100 + body_a->ofsY;
            place_targets((struct Actor *)body_b, x, y, 0x3C, -1);
            jumpHeight = 0x40;
            body_b->arcHeight = jumpHeight;
            set_motion_offsets((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = hero_b_step_window_4008;
    }
}

/*
 * Hero B's step window: each frame it steps hero B and, when its arc mark is reached, clears
 * sound 0x88 and resets hero A's action. While the window is open (progress between lead4 and
 * end) it waits for a held key (keys bits 1-2) to pick a pose and play the pair frames; the
 * timer's high nibble records the choice and sets the next state (hero_b_go_to_a_speed or
 * hero_a_place_at_b). Once motion is done it aims hero B at hero A and moves to hero_b_step_scaled.
 */
void hero_b_step_window_4008(struct HeroBody *owner)
{
    struct Hero *hero_b;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 end;
    s32 rate;
    s32 lead_far;
    s32 lead_mid;
    s32 near_edge;

    a_body = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    b_body = &hero_b->body;
    partner = owner->owner;
    step_motion((struct Actor *)b_body);
    if (step_reached_at(&hero_b->body, arc_mark(hero_b->body.dhStep, hero_b->body.ground)))
    {
        set_slot_value(0x88, -1);
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action((struct SpriteObj *)a_body, 0, 0x2031, 0);
            a_body->sprite->flags.bits.mode = 0;
        }
    }
    rate = (s16)b_body->motionStart;
    lead_far = rate * -8 + 0x4000;
    lead_mid = 0x4000 - rate * 4;
    near_edge = lead_mid;
    end = rate * 10 + 0x4000;

    if (b_body->progress < end)
        ((struct HeroFlagBits *)&b_body->flags)->active = 0;

    if ((HERO_WORK(b_body)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, lead_far))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, lead_mid, end))
    {
        u32 kind;

        set_body_part((struct SpriteObj *)b_body, 2, 0x18, 0, 0);
        kind = gWorld->mode.byte & 0xC0;
        if (kind == 0x80)
            set_body_part((struct SpriteObj *)a_body, 1, 0x18, 0, 0);
        else if (kind == 0x40)
            set_body_part((struct SpriteObj *)a_body, 0xFF000000, 0x18, 0, 0);

        if ((gWorld->mode.byte & 0xC0) != 0 && (gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(7, a_body, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)b_body);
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
            HERO_WORK(b_body)->timing = (HERO_WORK(b_body)->timing & 0xFFF) | 0x3000;
        }
        else if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(3, b_body, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)b_body);
            obj_free_parts((struct SpriteObj *)a_body);
            world_mode_set_bit5();
            if (!world_mode_bit2())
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

    if (step_reached(b_body, end))
    {
        world_mode_set_bit5();
        HERO_WORK(b_body)->timing = (HERO_WORK(b_body)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)b_body);
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (b_body->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(b_body)->timing = (HERO_WORK(b_body)->timing & 0xFFF) | 0x1000;
    obj_free_parts((struct SpriteObj *)a_body);
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b_body);
    body_set_pose(6, b_body, 0x2E, 0);

after_zero:
    {
        s32 tmode = HERO_WORK(b_body)->timing >> 12;

        if (tmode != 0 && step_in_window(b_body, near_edge, end))
        {
            if (tmode == 2)
            {
                void (*fn)(struct HeroBody *);

                HERO_WORK(b_body)->timing &= 0xFFF;
                fn = hero_b_go_to_a_speed;
                owner->state = fn;
                fn(owner);
                return;
            }
            if (tmode == 3)
            {
                void (*fn)(struct HeroBody *);

                HERO_WORK(b_body)->timing &= 0xFFF;
                fn = hero_a_place_at_b;
                owner->state = fn;
                fn(owner);
                return;
            }
        }
    }

    if (step_reached(b_body, lead_mid))
    {
        set_cur_flags_both(0x40000000);
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action((struct SpriteObj *)b_body, 0, 0x2060, 0);
            b_body->sprite->flags.bits.mode = 0;
        }
    }
    if (step_reached(b_body, end))
        set_cur_flags_both(0x40000000);

    if ((b_body->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            place_targets((struct Actor *)b_body, a_body->baseX / 0x100 + a_body->ofsX, a_body->baseY / 0x100 + a_body->ofsY,
                          a_body->baseZ / 0x100 + a_body->ofsZ - 12, -1);
            set_motion_speed_aux((struct Actor *)b_body, 0, 0x33);
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            if (b_body->part->slot == -1)
                sprite_set_action((struct SpriteObj *)b_body, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)b_body, 6, 0x204D, 0);
            b_body->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(b_body)->timing &= 0xFFF;
        owner->state = hero_b_step_scaled;
    }
}

/* Moves hero B down onto hero A's head: while B is below A's top (A's ofsZ), A's sprite is squashed
 * to B's height (scale 0x100 = full size, sound 0x7C when it starts). Once B's motion is done, B
 * takes pose 4 and goes on to hero_b_go_to_partner_height. */
void hero_b_step_scaled(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    s32 bZ;
    s32 aTop;

    step_motion_scaled((struct Actor *)body_b);
    bZ = body_b->posZ / 0x100;
    aTop = body_a->ofsZ;
    if (bZ < aTop)
    {
        if ((s16)body_a->sprite->scale == 0x100)
            set_slot_value(0x7C, -1);
        body_a->sprite->scale = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(bZ << 8, aTop);
    }
    if ((body_b->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 4, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 4, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_b_go_to_partner_height;
    }
}

/* Once hero B's animation is done: plays sound 0x2B and sends B in a jump (action 5) to its partner's
 * target, arcing a bit above the partner's top (its ofsZ, or the frame height of a non-hero partner). */
void hero_b_go_to_partner_height(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->owner;
    s32 t;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    if (body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE)
    {
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            x = partner->baseX / 0x100 + partner->ofsX;
            y = partner->baseY / 0x100 + partner->ofsY;
            z = partner->baseZ / 0x100 + partner->ofsZ;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            if (partner == (struct HeroBody *)((u8 *)partner->part + 8))
            {
                height = partner->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)partner, 0);
                height = partner->unk47;
            }
            t = partner->baseZ;
            if (t < 0)
                t += 0xFF;
            height += t >> 8;
            /* the arc's extra height: 3600 / (height^2 / 64 + 60) */
            t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0xE10, (height * height) / 64 + 0x3C);
            height += t;
            body_b->arcHeight = height;
            set_motion_offsets((struct Actor *)body_b, 0x600);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = hero_b_partner_height_4c48;
    }
}

/* Steps hero B's partner-height move. Hero B's motion advances each frame; at the trigger steps it draws
 * the frames, and a key press inside the window (or reaching its end) starts the contact action. Once the
 * motion is done, both heroes get their sprite actions, mirror flags and poses back. */
void hero_b_partner_height_4c48(struct HeroBody *body)
{
    struct HeroBody *bodyA;
    struct Hero *heroB;
    struct HeroBody *bodyB;
    struct HeroBody *partner;
    s32 endStep;
    s32 fullStep;
    s32 rate;
    s32 lead10;
    s32 lead7;
    u32 actionCode;
    s32 linkResult;
    u16 spriteScale;
    u32 arcSpeed;
    u32 arcPeak;
    s32 peak;
    u32 passed;
    s32 progress;

    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    partner = body->owner;
    endStep = 0x4000;
    fullStep = 0x4000;
    step_motion((struct Actor *)bodyB);
    rate = (s16)heroB->body.motionStart;
    lead10 = endStep - (((rate << 2) + rate) << 1);
    lead7 = endStep + rate * -7;
    endStep += (rate << 2) + rate;

    if (bodyB->progress < endStep)
        ((struct HeroFlagBits *)&bodyB->flags)->active = 0;

    if ((HERO_WORK(bodyB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(bodyB, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(bodyA, bodyB, partner);
        else
            body_speed_100(bodyA, bodyB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(bodyB, lead7, endStep))
    {
        set_body_part((struct SpriteObj *)bodyB, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, bodyB, -0x2A, 0);
            obj_free_parts((struct SpriteObj *)bodyB);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(bodyA, bodyB, partner);
                else
                    body_speed_100(bodyA, bodyB, partner);
                display_flush();
            }
            HERO_WORK(bodyB)->timing = (HERO_WORK(bodyB)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(bodyB)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached(bodyB, endStep))
    {
        world_mode_set_bit5();
        HERO_WORK(bodyB)->timing = (HERO_WORK(bodyB)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(bodyA, bodyB, partner);
        else
            body_speed_100(bodyA, bodyB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)bodyB);
        goto after_zero;
    }

    if (bodyB->progress > endStep)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(bodyB)->timing = (HERO_WORK(bodyB)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(bodyA, bodyB, partner);
    else
        body_speed_100(bodyA, bodyB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)bodyB);
    body_set_pose(6, bodyB, -0x2A, 0);

after_zero:
    {
        s32 timerMode = HERO_WORK(bodyB)->timing >> 12;

        if (timerMode != 0 && step_in_window(bodyB, fullStep, endStep))
        {
            if (timerMode > 1)
            {
                actionCode = 0x040A1189;
                ((struct HeroCcBits *)&bodyB->cc)->low = 0;
                bodyB->scale = 0x100;
            }
            else
            {
                actionCode = 0x040A1089;
                ((struct HeroCcBits *)&bodyB->cc)->low = 0;
                bodyB->scale = 0x100;
            }
            linkResult = resolve_contact_action((struct PartnerObj *)bodyB, (struct PartnerObj *)partner, 0, 0, actionCode);
            bodyB->count++;
            if (!(actionCode & 0x10000) && linkResult == 1)
            {
                obj_slot_update((struct Actor *)bodyB);
                return;
            }
            if (timerMode > 1)
                effect_spawn_at(0x2E10, bodyB->posX / 0x100, bodyB->posY / 0x100, bodyB->posZ / 0x100, (struct Actor *)partner);
            else
                effect_spawn_at(0x6E3, bodyB->posX / 0x100, bodyB->posY / 0x100, bodyB->posZ / 0x100, (struct Actor *)partner);
            HERO_WORK(bodyB)->timing &= 0xFFF;
            ((struct HeroFlagBits *)&bodyB->flags)->active = 1;
        }
    }

    spriteScale = bodyA->sprite->scale;
    if ((s16)bodyA->sprite->scale <= 0xFF)
    {
        bodyA->sprite->scale = spriteScale + 8;
        if ((s16)bodyA->sprite->scale > 0x100)
            bodyA->sprite->scale = 0x100;
    }

    arcSpeed = bodyB->dhStep;
    arcPeak = bodyB->ground;
    peak = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(arcPeak << 14, arcSpeed);
    // The arc's peak lies between the progress before this step and after it.
    if (HERO_WORK(bodyB)->step > peak)
    {
        passed = 0;
        goto fail;
    }
    progress = bodyB->progress;
    passed = 1;
    if (progress >= peak)
        goto done;
fail:
    passed = 0;
done:
    if (passed)
    {
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->part->slot == -1)
                sprite_set_action((struct SpriteObj *)bodyB, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyB, 6, 0x204D, 0);
            bodyB->sprite->flags.bits.mode = 1;
        }
    }

    if (step_reached(bodyB, 0x4000))
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            sprite_set_action((struct SpriteObj *)bodyB, 6, 0x2060, 0);
            bodyB->sprite->flags.bits.mode = 0;
        }
    }

    if ((bodyB->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        struct ActorPart *data;
        struct Sprite *sprite;
        s16 *span;
        s32 mirror;

        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            data = bodyA->part;
            place_targets((struct Actor *)bodyA, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            set_motion_start((struct Actor *)bodyA, 0x300);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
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
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            data = bodyB->part;
            place_targets((struct Actor *)bodyB, data->targetX / 0x100, data->targetY / 0x100, data->targetH / 0x100, -1);
            bodyB->arcHeight = bodyB->baseZ / 0x100 + 0x28;
            set_motion_offsets((struct Actor *)bodyB, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            start_action_4((struct Actor *)bodyB);
        }
    }
}


/* step_reached with the early exit going straight to the end. */
static inline u8 step_reached_2(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (HERO_WORK(a)->step > x)
    {
        r = 0;
        goto done;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
    r = 0;
done:
    return r;
}

/* step_reached written with one exit. */
static inline u32 step_reached_1(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (HERO_WORK(a)->step <= x)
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

/* step_reached without the clamps, for a mark already in range. */
static inline u8 step_reached_in_range(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (HERO_WORK(a)->step > x)
    {
        r = 0;
        goto done;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
    r = 0;
done:
    return r;
}

/* HeroBody.mode bits 1-2 are 2 or 4 while the body is on the field */
#define BODY_ON_FIELD(body) (((body)->mode & 6) == 2 || ((body)->mode & 6) == 4)

/* HeroBody.flags: the motion started with place_targets has arrived */
#define BODY_MOTION_DONE 0x20



/*
 * Sends hero B, from standstill and speeding up (accel 0xB3), to hero A's target point plus
 * hero A's offsets, 0x10 below hero A's height, in action 6. Then hands over to
 * hero_b_step_scaled_flags.
 */
void hero_b_go_to_a_speed(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    s32 x;
    s32 y;
    s32 z;

    /* mode bits 1-2 are 2 or 4 while the body is on the field */
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        x = body_a->baseX / 0x100 + body_a->ofsX;
        y = body_a->baseY / 0x100 + body_a->ofsY;
        z = body_a->baseZ / 0x100 + body_a->ofsZ - 0x10;
        place_targets((struct Actor *)body_b, x, y, z, -1);
        set_motion_speed_aux((struct Actor *)body_b, 0, 0xB3);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        /* pose -1 and -2 pick each hero's own sprite set */
        if (body_b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_b, 6, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 6, 0x204D, 0);
        body_b->sprite->flags.bits.mode = 1;
    }
    HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
    body->state = hero_b_step_scaled_flags;
}

/* Step length within x and progress at least x (x clamped to 0x7FFF). */
static inline u32 step_reached_max(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x > 0x7FFF)
        x = 0x7FFF;
    if (HERO_WORK(a)->step <= x)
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

/* step_reached_max with an early exit: the label in front of the progress test keeps its
   address from being derived from the step address. */
static inline u32 step_reached_max_exit(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x > 0x7FFF)
        x = 0x7FFF;
    if (HERO_WORK(a)->step > x)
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

void hero_b_step_scaled_flags(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = world->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 z;
    s32 ofs_z;
    s32 limit_a = 0x4000;
    s32 limit_b = 0x4000;

    step_motion_scaled((struct Actor *)body_b);
    z = body_b->posZ / 0x100;
    ofs_z = hero_a->body.ofsZ;
    if (z < ofs_z)
    {
        if ((s16)body_a->sprite->scale == 0x100)
        {
            set_slot_value(0x7C, -1);
            if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
            {
                sprite_set_action((struct SpriteObj *)body_b, 1, 0x2060, 0);
                body_b->sprite->flags.bits.mode = 1;
            }
        }
        body_a->sprite->scale = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(z << 8, ofs_z);
    }
    if (step_reached_max_exit(body_b, limit_a))
        set_cur_flags_both(0x40000000);
    if (step_reached_max(body_b, limit_b))
        set_cur_flags_both(0x40000000);
    if ((body_b->flags & 0x20) != 0)
    {
        effect_spawn_at(0x2F7D, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, (struct Actor *)body_b);
        body->state = hero_b_go_to_partner_height_2;
    }
}

/*
 * Once hero B's animation has finished: plays sound 0x2B and sends hero B on a
 * high arc onto its target (higher the higher the target stands), in its jump
 * pose, then hands over to hero_b_arrive_59a8.
 */
void hero_b_go_to_partner_height_2(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->owner;
    s32 term;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    /* sprite flags bit 3: the animation has finished */
    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            z = target->baseZ / 0x100 + target->ofsZ;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            /* the target's own body uses its offset, a part its current frame */
            if (target == (struct HeroBody *)((u8 *)target->part + 8))
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)target, 0);
                height = target->unk47;
            }
            /* + targetZ / 0x100 */
            term = target->baseZ;
            if (term < 0)
                term += 0xFF;
            height += term >> 8;
            /* the jump's peak: the target's height plus 10000 / (height^2 / 0x40 + 100) */
            term = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x2710, (height * height) / 64 + 0x64);
            height += term;
            body_b->arcHeight = height;
            set_motion_offsets((struct Actor *)body_b, 0x600);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = hero_b_arrive_59a8;
    }
}

void hero_b_arrive_59a8(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *a;
    struct HeroBody *b;
    struct HeroBody *partner;
    s32 rate;
    s32 lead4;
    s32 near;
    s32 lead2;
    s32 end;
    u16 scale;

    hero_a = gWorld->slots[HERO_SLOT_A];
    a = &hero_a->body;
    b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    step_motion((struct Actor *)b);

    scale = a->sprite->scale;
    if ((s16)a->sprite->scale <= 0xFF)
    {
        a->sprite->scale = scale + 0x10;
        if ((s16)a->sprite->scale > 0xFF)
        {
            a->sprite->scale = 0x100;
            if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
            {
                s32 x = ((partner->baseX + a->baseX) / 0x100 + partner->ofsX) / 2;
                s32 y = ((partner->baseY + a->baseY) / 0x100 + partner->ofsY) / 2;

                place_targets((struct Actor *)a, x, y, 0, -1);
                set_motion_start((struct Actor *)a, 0x400);
            }
            if (BODY_ON_FIELD(a))
            {
                struct Sprite *sprite;
                s16 *jumpX;
                s32 mirror;

                if (a->part->slot == -1)
                    sprite_set_action((struct SpriteObj *)a, 0, 0x2002, 0);
                else
                    sprite_set_action((struct SpriteObj *)a, 0, 0x204F, 0);
                sprite = a->sprite;
                mirror = 0;
                jumpX = &HERO_WORK(a)->span.a;
                if (!(jumpX[0] < jumpX[1]))
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
                a->sprite->flags.bits.mode = 0;
            }
            if (BODY_ON_FIELD(a))
            {
                a->state = 0;
                enter_finish_rebuild((struct Actor *)a);
            }
        }
    }

    if (step_reached_in_range(b, arc_mark((s32)b->dhStep, b->ground)) && BODY_ON_FIELD(b))
    {
        if (b->part->slot == -1)
            sprite_set_action((struct SpriteObj *)b, 6, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)b, 6, 0x204D, 0);
        b->sprite->flags.bits.mode = 1;
    }

    end = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((s32)b->ground << 14, b->dhStep);
    rate = (s16)b->motionStart;
    lead4 = end - rate * 4;
    near = end - rate * 2;
    lead2 = near;
    end += rate * 10;

    if (b->progress < end)
        ((struct HeroFlagBits *)&b->flags)->active = 0;

    if ((HERO_WORK(b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, lead4))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(a, b, partner);
        else
            body_speed_100(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, near, end))
    {
        set_body_part((struct SpriteObj *)a, 1, 0, -0x22, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(1, a, -0x16, -0x22);
            obj_free_parts((struct SpriteObj *)a);
            world_mode_set_bit4();
            if (!world_mode_other_keys(1))
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(a, b, partner);
                else
                    body_speed_100(a, b, partner);
                display_flush();
            }
            HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, end))
    {
        world_mode_set_bit4();
        HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a);
        goto after_zero;
    }

    if (b->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_other_keys(1))
        goto after_zero;

    HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a);
    body_set_pose(6, a, -0x16, -0x22);

after_zero:
    {
        s32 tmode = HERO_WORK(b)->timing >> 12;

        if (tmode != 0 && step_in_window(b, lead2, end) && tmode > 1)
        {
            void (*fn)(struct HeroBody *);

            HERO_WORK(b)->timing &= 0xFFF;
            fn = hero_a_anim_by_pose;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (step_reached_1(b, near) && BODY_ON_FIELD(a))
    {
        sprite_set_action((struct SpriteObj *)a, 1, 0x2031, 0);
        a->sprite->flags.bits.mode = 1;
    }

    if (b->progress >= end)
    {
        if (BODY_ON_FIELD(a))
        {
            sprite_set_action((struct SpriteObj *)a, 0, -1, 0);
            ((struct HeroMirrorBits *)&a->sprite->mirror)->flip = 0;
            a->sprite->flags.bits.mode = 0;
        }
        HERO_WORK(b)->timing &= 0xFFF;
        body->state = hero_b_step_done_6274;
    }
}

void hero_b_step_done_6274(struct HeroBody *body)
{
    s32 end;
    struct HeroBody *a;
    struct HeroBody *b;
    struct HeroBody *partner;
    s32 rate;
    s32 lead10;
    s32 lead7;
    s32 full;

    a = &gWorld->slots[HERO_SLOT_A]->body;
    b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->owner;
    end = 0x4000;
    step_motion((struct Actor *)b);

    if (step_reached_1(b, end))
    {
        set_slot_value(0x55, -1);
        if (BODY_ON_FIELD(b))
        {
            sprite_set_action((struct SpriteObj *)b, 7, 0x2060, 0);
            b->sprite->flags.bits.mode = 0;
        }
    }

    rate = (s16)b->motionStart;
    lead10 = rate * -10 + 0x4000;
    lead7 = rate * -7 + 0x4000;
    full = 0x4000;
    end = full + rate * 5;

    if (b->progress < end)
        ((struct HeroFlagBits *)&b->flags)->active = 0;

    if ((HERO_WORK(b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_50(a, b, partner);
        else
            body_speed_100(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, lead7, end))
    {
        set_body_part((struct SpriteObj *)b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, b, -0x2A, 0);
            obj_free_parts((struct SpriteObj *)b);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(a, b, partner);
                else
                    body_speed_100(a, b, partner);
                display_flush();
            }
            HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, end))
    {
        world_mode_set_bit5();
        HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)b);
        goto after_zero;
    }

    if (b->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b);
    body_set_pose(6, b, -0x2A, 0);

after_zero:
    {
        s32 tmode = HERO_WORK(b)->timing >> 12;
        u32 cb;
        s32 link;

        if (tmode != 0 && step_in_window(b, full, end))
        {
            if (tmode > 1)
            {
                cb = 0x040A1389;
                ((struct HeroCcBits *)&b->cc)->low = 0;
            }
            else
            {
                cb = 0x040A1289;
                ((struct HeroCcBits *)&b->cc)->low = 0;
            }
            b->scale = 0x100;
            link = resolve_contact_action((struct PartnerObj *)b, (struct PartnerObj *)partner, 0, 0, cb);
            b->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update((struct Actor *)b);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E29, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, (struct Actor *)partner);
            else
                effect_spawn_at(0x6F7, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, (struct Actor *)partner);
            HERO_WORK(b)->timing &= 0xFFF;
            ((struct HeroFlagBits *)&b->flags)->active = 1;
        }
    }

    if ((b->flags & BODY_MOTION_DONE) == 0)
        return;

    if (BODY_ON_FIELD(a))
    {
        place_targets((struct Actor *)a, a->part->targetX / 0x100, a->part->targetY / 0x100, a->part->targetH / 0x100, -1);
        set_motion_start((struct Actor *)a, 0x300);
    }
    if (BODY_ON_FIELD(a))
    {
        if (a->part->slot == -1)
            sprite_set_action((struct SpriteObj *)a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&a->sprite->mirror)->flip =
            ((struct HeroSpan *)&HERO_WORK(a)->span.a)->a >= ((struct HeroSpan *)&HERO_WORK(a)->span.a)->b;
        a->sprite->flags.bits.mode = 0;
    }
    if (BODY_ON_FIELD(a))
    {
        a->state = 0;
        enter_finish_rebuild((struct Actor *)a);
    }
    set_slot_value(0x2B, -1);
    if (BODY_ON_FIELD(b))
    {
        place_targets((struct Actor *)b, b->part->targetX / 0x100, b->part->targetY / 0x100, b->part->targetH / 0x100, -1);
        b->arcHeight = b->baseZ / 0x100 + 0x28;
        set_motion_offsets((struct Actor *)b, 0x7CC);
    }
    if (BODY_ON_FIELD(b))
    {
        b->state = 0;
        start_action_4((struct Actor *)b);
    }
}

/*
 * Once hero A's animation has finished: spawns effect 0x2FAC at hero A and sends it (speed 0x600)
 * to hero B's target point plus hero B's x/y offsets, at ground height, in action 5. Then hands
 * over to hero_pair_anim_set.
 */
void hero_a_go_to_b_target(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    s32 x;
    s32 y;
    s32 z;

    /* sprite flags bit 3: the animation has finished */
    if ((body_a->sprite->flags.byte & 8) != 0)
    {
        effect_spawn_at(0x2FAC, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, (struct Actor *)body_a);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            x = body_b->baseX / 0x100 + body_b->ofsX;
            y = body_b->baseY / 0x100 + body_b->ofsY;
            z = body_b->baseZ / 0x100;
            place_targets((struct Actor *)body_a, x, y, z, -1);
            set_motion_speed_aux((struct Actor *)body_a, 0x600, 0);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            /* pose -1 and -2 pick each hero's own sprite set */
            if (body_a->part->slot == -1)
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x204D, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        body->state = hero_pair_anim_set;
    }
}

/*
 * Moves hero A on towards hero B's target. Once it arrives: plays sound 0xAE, puts both heroes
 * (those on the field) in action 2 (hero A anim 0x2031, hero B 0x2060), then hands over to
 * hero_b_go_to_partner_aux.
 */
void hero_pair_anim_set(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;

    step_motion_scaled((struct Actor *)body_a);
    if ((body_a->flags & BODY_MOTION_DONE) != 0)
    {
        set_slot_value(0xAE, -1);
        if (BODY_ON_FIELD(body_a))
        {
            sprite_set_action((struct SpriteObj *)body_a, 2, 0x2031, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (BODY_ON_FIELD(body_b))
        {
            sprite_set_action((struct SpriteObj *)body_b, 2, 0x2060, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_b_go_to_partner_aux;
    }
}

/*
 * Once hero B's animation has finished: plays sound 0xA7 and sends hero B, from standstill and
 * speeding up (accel 0x200), to the target's point plus its offsets. Then hands over to
 * hero_b_step_to_partner_6da0.
 */
void hero_b_go_to_partner_aux(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *target = body->owner;
    s32 x;
    s32 y;
    s32 z;

    /* sprite flags bit 3: the animation has finished */
    if ((body_b->sprite->flags.byte & 8) != 0)
    {
        set_slot_value(0xA7, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            z = target->baseZ / 0x100 + target->ofsZ;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            set_motion_speed_aux((struct Actor *)body_b, 0, 0x200);
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = hero_b_step_to_partner_6da0;
    }
}

void hero_b_step_to_partner_6da0(struct HeroBody *body)
{
    struct HeroBody *a;
    struct Hero *hero_b;
    struct HeroBody *b;
    struct HeroBody *partner;
    s32 end;
    s32 near;
    s32 full;
    s32 rate;
    s32 lead10;

    a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = gWorld->slots[HERO_SLOT_B];
    b = &hero_b->body;
    partner = body->owner;
    near = 0x4000;
    lead10 = 0x4000;
    end = 0x4000;
    step_motion_scaled((struct Actor *)b);
    a->posX = b->posX;
    a->posY = b->posY;
    a->posZ = b->posZ;

    if (step_reached_1(b, end))
    {
        set_slot_value(0x55, -1);
        if (BODY_ON_FIELD(a))
        {
            sprite_set_action((struct SpriteObj *)a, 3, 0x2031, 0);
            a->sprite->flags.bits.mode = 0;
        }
        if (BODY_ON_FIELD(b))
        {
            sprite_set_action((struct SpriteObj *)b, 3, 0x2060, 0);
            b->sprite->flags.bits.mode = 0;
        }
    }
    if (step_reached_2(b, near))
        set_cur_flags_both(0x40000000);
    if (step_reached_1(b, end))
        set_cur_flags_both(0x40000000);
    gWorld->flagsC.bits.bit6 = 1;

    rate = (s16)b->motionStart;
    lead10 = -(((rate << 2) + rate) << 1) + 0x4000;
    near = 0x4000 - rate * 6;
    end = rate * 6 + 0x4000;
    full = 0x4000;

    if (b->progress < end)
        ((struct HeroFlagBits *)&b->flags)->active = 0;

    if ((HERO_WORK(b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_30(a, b, partner);
        else
            body_speed_100(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, near, end))
    {
        set_body_part((struct SpriteObj *)b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, b, -0x2A, 0);
            obj_free_parts((struct SpriteObj *)b);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(a, b, partner);
                else
                    body_speed_100(a, b, partner);
                display_flush();
            }
            HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x2000;
        }
    }

    if ((HERO_WORK(b)->timing >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, end))
    {
        world_mode_set_bit5();
        HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)b);
        goto after_zero;
    }

    if (b->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    HERO_WORK(b)->timing = (HERO_WORK(b)->timing & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b);
    body_set_pose(6, b, -0x2A, 0);

after_zero:
    {
        s32 tmode = HERO_WORK(b)->timing >> 12;
        u32 cb;
        s32 link;

        if (tmode != 0 && step_in_window(b, full, end))
        {
            if (tmode > 1)
            {
                cb = 0x040A1589;
                ((struct HeroCcBits *)&b->cc)->low = 0;
                b->scale = 0x100;
            }
            else
            {
                cb = 0x040A1489;
                ((struct HeroCcBits *)&b->cc)->low = 0;
                b->scale = 0x100;
            }
            link = resolve_contact_action((struct PartnerObj *)b, (struct PartnerObj *)partner, 0, 0, cb);
            b->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update((struct Actor *)b);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E47, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, (struct Actor *)partner);
            else
                effect_spawn_at(0x70B, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, (struct Actor *)partner);
            HERO_WORK(b)->timing &= 0xFFF;
            ((struct HeroFlagBits *)&b->flags)->active = 1;
        }
    }

    gWorld->flagsC.bits.bit6 = 0;
    if ((b->flags & 0x20) != 0)
        body->state = (void (*)(struct HeroBody *))hero_pair_settle;
}



/* Once hero B's sprite has flag 8 set, each active hero jumps back to its home position
   (an arc 0x28 above it, duration 0x7CC) and starts action 4; sound 0x2B plays in between.
   (song_play_at_volume would fit set_slot_value: it queues a song and sets player 0's volume.) */
void hero_pair_settle(void)
{
    struct HeroBody *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *hero_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((hero_b->sprite->flags.byte & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            place_targets((struct Actor *)hero_a, hero_a->part->targetX / 0x100, hero_a->part->targetY / 0x100,
                          hero_a->part->targetH / 0x100, -1);
            hero_a->arcHeight = hero_a->baseZ / 0x100 + 0x28;
            set_motion_offsets((struct Actor *)hero_a, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            hero_a->state = 0;
            start_action_4((struct Actor *)hero_a);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(hero_b->mode))
        {
            place_targets((struct Actor *)hero_b, hero_b->part->targetX / 0x100, hero_b->part->targetY / 0x100,
                          hero_b->part->targetH / 0x100, -1);
            hero_b->arcHeight = hero_b->baseZ / 0x100 + 0x28;
            set_motion_offsets((struct Actor *)hero_b, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(hero_b->mode))
        {
            hero_b->state = 0;
            start_action_4((struct Actor *)hero_b);
        }
    }
}
