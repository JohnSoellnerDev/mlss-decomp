/* Hero A's jump onto hero B and the place actions that finish a pair attack, including the new
 * partner pick. */

#include "global.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "struct/sys.h"
#include "struct/hero_sprite.h"
#include "struct/hero_data.h"
#include "struct/hero_cc_bits.h"
#include "struct/world_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_span.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/place_actions.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "ram_routines.h"
#include "battle/partner_contact.h"
#include "structs.h"
#include "hero/pair_arrive.h"

extern struct Sys gSys;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit step_motion sets when the body has reached its motion target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroBody.timer bits 0-11 count how often the current move has repeated; the upper bits are flags. */
#define HERO_TIMER_COUNT_MASK 0xFFF

extern struct World *gWorld;

/* Starts hero A's move onto hero B: sets the top two bits of gWorld->mode.byte, plays sound
   0x2B and, if A is active, sends it to B's position plus B's offset (A's height offset
   unk47 taken off) and starts its action 5 (0x2000, or 0x204D if A has a pose). Next state:
   hero_a_join_b. */
void hero_a_place_at_b(struct HeroBody *body)
{
    struct HeroBody *hero_a;
    struct HeroBody *hero_b;
    s32 ofsZ;
    u8 mode;

    mode = gWorld->mode.byte;
    gWorld->mode.byte = mode | 0xC0;
    hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    find_frame_entry((struct FrameObj *)hero_a, 0);
    set_slot_value(0x2B, -1);
    if (HERO_MODE_ACTIVE(hero_a->mode))
    {
        ofsZ = -hero_a->unk47;
        place_targets((struct Actor *)hero_a,
                      (hero_b->targetX / 0x100) + hero_b->ofsX,
                      (hero_b->targetY / 0x100) + hero_b->ofsY,
                      (hero_b->targetZ / 0x100) + ofsZ, -1);
        set_motion_start((struct Actor *)hero_a, 0x300);
    }
    if (HERO_MODE_ACTIVE(hero_a->mode))
    {
        if (hero_a->data->poseIndex == -1)
        {
            sprite_set_action((struct SpriteObj *)hero_a, 5, 0x2000, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)hero_a, 5, 0x204D, 0);
        }
        ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 1;
    }
    body->state = hero_a_join_b;
}

/* Hero A moves onto hero B; once it arrives, both switch to their next action,
   B is sent towards its target, A takes B's position and the landing effect spawns. */
void hero_a_join_b(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *a = &hero_a->body;
    struct HeroBody *b = &gWorld->slots[HERO_SLOT_B]->body;
    s32 x;
    s32 y;
    s32 z;

    step_motion((struct Actor *)a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action((struct SpriteObj *)a, 2, 0x2031, 0);
            ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(b->mode))
        {
            sprite_set_action((struct SpriteObj *)b, 2, 0x2060, 0);
            ((struct HeroSpriteBits *)&b->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(b->mode))
        {
            place_targets((struct Actor *)b,
                          (b->targetX / 0x100) + b->ofsX + 0x10,
                          (b->targetY / 0x100) + b->ofsY,
                          0, -1);
            b->height = b->targetZ / 0x100 + 4;
            set_motion_offsets((struct Actor *)b, 0x600);
        }
        x = b->posX;
        a->posX = x;
        y = b->posY;
        a->posY = y;
        z = b->posZ;
        a->posZ = z;
        effect_spawn_at(0x2F7D, x / 0x100, y / 0x100, z / 0x100, (struct ActorObj *)a);
        b->unkAE &= HERO_TIMER_COUNT_MASK;
        body->state = hero_b_step_frames_7954;
    }
}

/* Hero B steps and carries hero A along: frame and layer values at the marks before the end of
   the step, a body part and pose on the B key, the timer modes, then the step animations. */
void hero_b_step_frames_7954(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 lead6;
    void (*fn)(struct HeroBody *);

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    end = 0x4000;
    full = 0x4000;
    step_motion((struct Actor *)heroB);
    heroA->posX = heroB->posX;
    heroA->posY = heroB->posY;
    heroA->posZ = heroB->posZ;
    rate = (s16)heroB->handle;
    lead10 = end - (((rate << 2) + rate) << 1);
    lead6 = end - (((rate << 1) + rate) << 1);
    end += rate << 3;

    if (heroB->progress < end)
    {
        ((struct HeroFlagBits *)&heroB->flags)->active = 0;
    }

    if ((heroB->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroB, lead10))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroB, lead6, end))
    {
        set_body_part((struct SpriteObj *)heroB, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(1, heroB, 0x2E, 0);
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
            heroB->unkAE = (heroB->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((heroB->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroB, end))
    {
        world_mode_set_bit5();
        heroB->unkAE = (heroB->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(heroA, heroB, partner);
        else
            body_speed_100(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroB);
        goto after_zero;
    }

    if (heroB->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if ((gWorld->mode.bits.m2 & ~2) != 0)
        goto after_zero;

    heroB->unkAE = (heroB->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(heroA, heroB, partner);
    else
        body_speed_100(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroB);
    body_set_pose(6, heroB, 0x2E, 0);

after_zero:
    {
        s32 tmode = heroB->unkAE >> 12;
        if (tmode != 0 && step_in_window(heroB, full, end) && tmode > 1)
        {
            heroB->unkAE &= 0xFFF;
            fn = hero_pair_settle_b;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (step_reached(heroB, 0x4000))
    {
        set_slot_value(0x2E, -1);
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 3, 0x2031, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 1;
        }
        if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroB, 3, 0x2060, 0);
            ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
        }
    }
    if ((heroB->flags & 0x20) != 0)
    {
        body->state = hero_b_settle_on_partner;
    }
}


/*
 * Once hero B's animation has finished: plays sound 0x130, puts both heroes in
 * action 4, and sends hero B on an arc onto its target (higher the higher the
 * target stands), then hands over to hero_a_follow_b.
 */
void hero_b_settle_on_partner(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *target = body->partner;
    s32 height;

    /* sprite flags bit 3: the animation has finished */
    if ((heroB->sprite->flags & 8) != 0)
    {
        set_slot_value(0x130, -1);
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 4, 0x2031, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 1;
        }
        if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroB, 4, 0x2060, 0);
            ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
        }
        if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
        {
            place_targets((struct Actor *)heroB,
                          (target->targetX / 0x100) + target->ofsX,
                          (target->targetY / 0x100) + target->ofsY,
                          (target->targetZ / 0x100) + target->ofsZ, -1);
            /* the target's own body uses its offset, a part its current frame */
            if (target == (struct HeroBody *)((u8 *)target->data + 8))
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry((struct FrameObj *)target, 0);
                height = target->unk47;
            }
            height += target->targetZ / 0x100;
            /* the jump's peak: the target's height plus 0x6E4 / (height^2 / 0x40 + 0x2A) */
            height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x6E4, (height * height) / 0x40 + 0x2A);
            heroB->height = height;
            set_motion_offsets((struct Actor *)heroB, 0x800);
        }
        body->state = hero_a_follow_b;
    }
}

/* Hero pair state: moves hero B and keeps hero A on B's position (A rides along). When B arrives
   (flags bit 5), plays sound 0x55, starts action 5 for each active hero (A: 0x2031, B: 0x2060, both
   with sprite mode 1) and goes on with hero_pair_link_fx. */
void hero_a_follow_b(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion((struct Actor *)heroB);
    heroA->posX = heroB->posX;
    heroA->posY = heroB->posY;
    heroA->posZ = heroB->posZ;
    if ((heroB->flags & 0x20) != 0)
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 5, 0x2031, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(heroB->mode))
        {
            sprite_set_action((struct SpriteObj *)heroB, 5, 0x2060, 0);
            ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_link_fx;
    }
}

/*
 * Once hero B's animation has finished, hero A's hit on the target is resolved: if it isn't
 * taken over (result 1, obj_slot_update), the target gets the hit effect and both heroes
 * jump back to their home positions and return to action 4.
 */
void hero_pair_link_fx(struct HeroBody *self)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->slots[HERO_SLOT_A];
    struct HeroBody *a = &hero_a->body;
    struct HeroBody *b = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *target = self->partner;
    s32 result;
    s32 x;
    s32 y;
    s32 z;

    /* sprite flags bit 3: the animation has finished */
    if ((b->sprite->flags & 8) != 0)
    {
        /* world flags bit 6 is set while the hit is being resolved */
        world->flagsC.bits.bit6 = 1;
        ((struct HeroCcBits *)&hero_a->body.cc)->low = 0;
        hero_a->body.scale = 0x100;
        result = resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)target, 0, 0, 0x040A1689);
        a->count++;
        if (result == 1)
        {
            obj_slot_update((struct Actor *)a);
            return;
        }
        if (target->data->unkF6 > 0 || (target->data->flags111 & 2) != 0)
        {
            x = (target->targetX / 0x100) + target->ofsX;
            y = (target->targetY / 0x100) + target->ofsY;
            z = (target->targetZ / 0x100) + target->ofsZ;
            effect_spawn_at(0x2E47, x, y, z, (struct ActorObj *)target);
        }
        gWorld->flagsC.bits.bit6 = 0;
        set_slot_value(0x2B, -1);

        /* Each hero jumps home, 0x10 above the target height, then starts action 4. */
        if ((a->mode & 6) == 2 || (a->mode & 6) == 4)
        {
            place_targets((struct Actor *)a, a->data->targetX / 0x100, a->data->targetY / 0x100,
                          a->data->targetH / 0x100, -1);
            a->height = a->targetZ / 0x100 + 0x10;
            set_motion_offsets((struct Actor *)a, 0x700);
        }
        if ((a->mode & 6) == 2 || (a->mode & 6) == 4)
        {
            a->state = 0;
            start_action_4((struct Actor *)a);
        }
        if ((b->mode & 6) == 2 || (b->mode & 6) == 4)
        {
            place_targets((struct Actor *)b, b->data->targetX / 0x100, b->data->targetY / 0x100,
                          b->data->targetH / 0x100, -1);
            b->height = b->targetZ / 0x100 + 0x10;
            set_motion_offsets((struct Actor *)b, 0x700);
        }
        if ((b->mode & 6) == 2 || (b->mode & 6) == 4)
        {
            b->state = 0;
            start_action_4((struct Actor *)b);
        }
    }
}

/*
 * Starts the pair attack's next round: hero A goes back to picking a partner, and hero B, in
 * action 0xC, jumps onto the target (a lower arc than hero_b_settle_on_partner's), then waits
 * in hero_pair_confirm_85ec.
 */
void hero_pair_settle_b(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *target = body->partner;
    s32 height;
    u8 mode;

    if (HERO_MODE_ACTIVE(heroA->mode))
    {
        heroA->state = hero_a_pick_partner;
    }
    set_slot_value(0x2B, -1);
    mode = gWorld->mode.byte;
    gWorld->mode.byte = mode | 0x0C;
    if (HERO_MODE_ACTIVE(heroB->mode))
    {
        sprite_set_action((struct SpriteObj *)heroB, 0xC, 0x204D, 0);
        ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(heroB->mode))
    {
        place_targets((struct Actor *)heroB,
                      (target->targetX / 0x100) + target->ofsX,
                      (target->targetY / 0x100) + target->ofsY,
                      (target->targetZ / 0x100) + target->ofsZ, -1);
        /* the target's own body uses its offset, a part its current frame */
        if (target == (struct HeroBody *)((u8 *)target->data + 8))
        {
            height = target->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)target, 0);
            height = target->unk47;
        }
        height += target->targetZ / 0x100;
        /* the jump's peak: the target's height plus 0x400 / (height^2 / 0x40 + 0x20) */
        height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x400, (height * height) / 0x40 + 0x20);
        heroB->height = height;
        set_motion_offsets((struct Actor *)heroB, 0x800);
    }
    heroB->unkAE &= 0xFFF;
    body->state = hero_pair_confirm_85ec;
}

void hero_pair_confirm_85ec(struct HeroBody *body)
{
    struct HeroBody *a;
    struct HeroBody *b;
    struct HeroBody *partner;
    s32 full;
    s32 rate;
    s32 lead12;
    s32 lead8;
    s32 end;

    a = &gWorld->slots[HERO_SLOT_A]->body;
    b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    end = 0x4000;
    step_motion((struct Actor *)b);

    if ((partner->mode & 6) == 6)
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        if (HERO_MODE_ACTIVE(b->mode))
            b->state = (void (*)(struct HeroBody *))hero_b_pair_finish;
        return;
    }

    full = 0x4000;
    rate = (s16)b->handle;
    lead12 = full + rate * -12;
    lead8 = full + rate * -8;
    end -= rate * -2;

    if (b->progress < end)
        ((struct HeroFlagBits *)&b->flags)->active = 0;

    if ((b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b, lead12))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(a, b, partner);
        else
            body_speed_100(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, lead8, end))
    {
        set_body_part((struct SpriteObj *)b, 2, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 2) != 0)
        {
            body_set_pose(2, b, 0x2E, 0);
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
            b->unkAE = (b->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((b->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(b, end))
    {
        world_mode_set_bit5();
        b->unkAE = (b->unkAE & 0xFFF) | 0x1000;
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

    b->unkAE = (b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)b);
    body_set_pose(6, b, 0x2E, 0);

after_zero:
    {
        s32 tmode = b->unkAE >> 12;
        u32 cb;
        s32 link;

        if (tmode != 0 && step_in_window(b, full, end))
        {
            if (tmode > 1)
            {
                cb = 0x040A1889;
                ((struct HeroCcBits *)&b->cc)->low = 0;
                b->scale = 0x100;
            }
            else
            {
                cb = 0x040A1789;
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
                effect_spawn_at(0x2E29, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, (struct ActorObj *)partner);
            else
                effect_spawn_at(0x6E3, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, (struct ActorObj *)partner);
            b->unkAE &= 0xFFF;
            ((struct HeroFlagBits *)&b->flags)->active = 1;
        }
    }

    if ((b->flags & 0x20) != 0)
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(b->mode))
        {
            sprite_set_action((struct SpriteObj *)b, 7, 0x204D, 0);
            ((struct HeroSpriteBits *)&b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_place_at_target;
    }
}

/* HeroSprite.flags: its animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.mode bits 1-2 say where it is: 2 or 4 = on the field. */
#define HERO_ON_FIELD(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

/* State: once hero B's animation has finished, and if it is on the field, gives it action 0xB with
   animation 0x204D and sets up its jump home: targets its data's position (in pixels), with an arc
   32 pixels above the target's height (motion offsets 0x700). Continues in hero_b_step_slot_anim. */
void hero_b_place_at_target(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroB = &hero->body;
    struct HeroData *data;
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 t;

    if ((heroB->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_ON_FIELD(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroB, 0xB, 0x204D, 0);
            ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
        }
        if (HERO_ON_FIELD(heroB->mode))
        {
            data = heroB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xFF;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xFF;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xFF;
            homeZ = t >> 8;
            place_targets((struct Actor *)heroB, homeX, homeY, homeZ, -1);
            t = heroB->targetZ;
            if (t < 0)
                t += 0xFF;
            heroB->height = (t >> 8) + 0x20;
            set_motion_offsets((struct Actor *)heroB, 0x700);
        }
        body->state = hero_b_step_slot_anim;
    }
}

/*
 * Steps hero B's jump. When it lands (flag 0x20, set by step_motion_checked) it plays sound 0x53
 * and, if hero B is on the field (mode 2 or 4), jumps back to its home position (its data's target)
 * at speed 0x400, with action 0 and animation 0x2002 (0x204F when its data has a pose), facing the
 * way it jumps; then it clears its state and rebuilds.
 */
void hero_b_pair_finish(void)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body = &hero->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    u8 *mode;
    s16 *jumpX;
    s32 mirror;
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 t;

    step_motion_checked((struct Actor *)body);
    if ((hero->body.flags & 0x20) != 0)
    {
        set_slot_value(0x53, -1);
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            data = body->data;
            t = data->targetX;
            if (t < 0)
                t += 0xFF;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xFF;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xFF;
            homeZ = t >> 8;
            place_targets((struct Actor *)body, homeX, homeY, homeZ, -1);
            set_motion_start((struct Actor *)body, 0x400);
        }
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
        {
            if (body->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)body, 0, 0x204F, 0);
            sprite = body->sprite;
            /* face left unless the jump goes right */
            mirror = 0;
            jumpX = &body->span.a;
            if (!(jumpX[0] < jumpX[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 0;
        }
        mode = &body->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            body->state = 0;
            enter_finish_rebuild((struct Actor *)body);
        }
    }
}

/*
 * Picks a new target for hero A: one of the six enemy slots, chosen uniformly at random
 * (reservoir sampling) among those on the field (mode 4), not flagged 0x20 and not the
 * current target's owner. Plays sound 0x2B (set_slot_value queues the song), then starts
 * hero A's jump onto the target: lands on its position plus its offsets, and the arc's
 * height grows with the target's height. Continues in hero_a_approach_91e0.
 */
void hero_a_pick_partner(struct HeroBody *body)
{
    struct HeroBody *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *target = body->partner;
    struct World *world;
    struct Hero *enemy;
    u8 *mode;
    s8 *ofs_z;
    u32 candidates = 0;
    s32 index;
    s32 next;
    s32 x;
    s32 y;
    s32 z;
    s32 height;
    s32 t;

    for (index = 0; index < 6; index += 2)
    {
        enemy = gWorld->slots[index];
        if ((enemy->body.mode & 6) == 4 && (enemy->flags110 & 0x20) == 0
            && enemy != (struct Hero *)body->partner->data)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
        next = index + 1;
        enemy = gWorld->slots[next];
        if ((enemy->body.mode & 6) == 4 && (enemy->flags110 & 0x20) == 0
            && enemy != (struct Hero *)body->partner->data)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
    }
    body->partner = target;
    set_slot_value(0x2B, -1);
    if ((hero_a->mode & 6) == 2 || (hero_a->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)hero_a, 0xC, 0x2000, 0);
        ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 0;
    }
    mode = &hero_a->mode;
    if ((*mode & 6) == 2 || (*mode & 6) == 4)
    {
        {
            s32 tx = target->targetX;
            if (tx < 0)
                tx += 0xFF;
            x = (tx >> 8) + target->ofsX;
        }
        t = target->targetY;
        if (t < 0)
            t += 0xFF;
        y = (t >> 8) + target->ofsY;
        z = target->targetZ;
        if (z < 0)
            z += 0xFF;
        z >>= 8;
        ofs_z = &target->ofsZ;
        z += *ofs_z;
        place_targets((struct Actor *)hero_a, x, y, z, -1);
        /* the target's own height: its Z offset if it is its owner's main body, else its frame's */
        if (target == (struct HeroBody *)((u8 *)target->data + 8))
        {
            height = *ofs_z;
        }
        else
        {
            find_frame_entry((struct FrameObj *)target, 0);
            height = target->unk47;
        }
        t = target->targetZ;
        if (t < 0)
            t += 0xFF;
        height += t >> 8;
        t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x6E4, (height * height) / 64 + 0x2A);
        height += t;
        hero_a->height = height;
        set_motion_offsets((struct Actor *)hero_a, 0x500);
    }
    hero_a->unkAE &= 0xFFF;
    body->state = hero_a_approach_91e0;
}



void hero_a_approach_91e0(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *a;
    struct HeroBody *b;
    struct HeroBody *partner;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead12;
    s32 lead8;

    hero = gWorld->slots[HERO_SLOT_A];
    a = &hero->body;
    b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    end = 0x4000;
    step_motion((struct Actor *)a);
    if ((partner->mode & 6) == 6)
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
            a->state = (void (*)(struct HeroBody *))hero_a_pair_finish;
        return;
    }

    full = 0x4000;
    rate = (s16)a->handle;
    lead12 = full + rate * -12;
    lead8 = full + rate * -8;
    end -= rate * -2;

    if (a->progress < end)
        ((struct HeroFlagBits *)&a->flags)->active = 0;

    if ((a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(a, lead12))
    {
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_20(a, b, partner);
        else
            body_speed_100(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a, lead8, end))
    {
        set_body_part((struct SpriteObj *)a, 1, 0x18, 0, 0);
        if ((gSys.keys[1].pressed & 1) != 0)
        {
            body_set_pose(2, a, 0x2E, 0);
            obj_free_parts((struct SpriteObj *)a);
            world_mode_set_bit4();
            if ((gWorld->mode.bits.m2 & ~1) == 0)
            {
                if ((gWorld->flagsC.byte & 8) != 0)
                    body_speed_100(a, b, partner);
                else
                    body_speed_100(a, b, partner);
                display_flush();
            }
            a->unkAE = (a->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((a->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(a, end))
    {
        world_mode_set_bit4();
        a->unkAE = (a->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC.byte & 8) != 0)
            body_speed_100(a, b, partner);
        else
            body_speed_100(a, b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a);
        goto after_zero;
    }

    if (a->progress > end)
        goto after_zero;

    if ((gSys.keys[1].pressed & 1) == 0)
    {
        if ((gSys.keys[1].pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto after_zero;

    a->unkAE = (a->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC.byte & 8) != 0)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a);
    body_set_pose(6, a, 0x2E, 0);

after_zero:
    {
        s32 tmode = a->unkAE >> 12;
        u32 cb;
        s32 link;

        if (tmode != 0 && step_in_window(a, full, end))
        {
            if (tmode > 1)
            {
                cb = 0x040A1A89;
                ((struct StepCcBits *)&a->cc)->low = 0;
                a->scale = 0x100;
            }
            else
            {
                cb = 0x040A1989;
                ((struct StepCcBits *)&a->cc)->low = 0;
                a->scale = 0x100;
            }
            link = resolve_contact_action((struct PartnerObj *)a, (struct PartnerObj *)partner, 0, 0, cb);
            a->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update((struct Actor *)a);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E29, a->posX / 0x100, a->posY / 0x100, a->posZ / 0x100, (struct ActorObj *)partner);
            else
                effect_spawn_at(0x6E3, a->posX / 0x100, a->posY / 0x100, a->posZ / 0x100, (struct ActorObj *)partner);
            a->unkAE &= 0xFFF;
            ((struct HeroFlagBits *)&a->flags)->active = 1;
        }
    }

    if (((struct HeroFlagBits *)&a->flags)->active == 0)
        return;
    set_slot_value(0x55, -1);
    if ((a->mode & 6) == 2 || (a->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)a, 7, 0x2000, 0);
        ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 1;
    }
    body->state = hero_a_place_at_target;
}

/* sprite_set_action ids for a hero standing still, without and with a pose. */
#define HERO_ACTION_STAND 0x2002
#define HERO_ACTION_STAND_POSED 0x204F

/* Hero A's state: once its current animation has finished, plays action 0xB and sets up a
   jump arc back to its home position (data->target), peaking 32 px above it, then lets
   hero_a_step_slot_anim fly the jump. */
void hero_a_place_at_target(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *hero_a = &hero->body;
    struct HeroData *data;
    s32 x;
    s32 y;
    s32 z;
    s32 t;

    if ((hero_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)hero_a, 0xB, 0x2000, 0);
            ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            /* home position, 8.8 -> pixels */
            data = hero_a->data;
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
            z = t >> 8;
            place_targets((struct Actor *)hero_a, x, y, z, -1);
            t = hero_a->targetZ;
            if (t < 0)
                t += 0xFF;
            hero_a->height = (t >> 8) + 0x20;
            set_motion_offsets((struct Actor *)hero_a, 0x700);
        }
        body->state = hero_a_step_slot_anim;
    }
}

/* Hero A's jump step: once A lands (step_motion_checked sets the motion-done flag), plays
   sound 0x53 and, while A is active, sends it back to its home position (data->target),
   makes it stand (mirrored unless spanA < spanB) and hands it to enter_finish_rebuild. */
void hero_a_pair_finish(void)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *hero_a = &hero->body;
    struct HeroData *data;
    struct HeroSprite *sprite;
    u8 *mode;
    s16 *span;
    s32 mirror;
    s32 x;
    s32 y;
    s32 z;
    s32 t;

    step_motion_checked((struct Actor *)hero_a);
    if ((hero->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            /* home position, 8.8 -> pixels */
            data = hero_a->data;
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
            z = t >> 8;
            place_targets((struct Actor *)hero_a, x, y, z, -1);
            set_motion_start((struct Actor *)hero_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            if (hero_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)hero_a, 0, HERO_ACTION_STAND, 0);
            else
                sprite_set_action((struct SpriteObj *)hero_a, 0, HERO_ACTION_STAND_POSED, 0);
            sprite = hero_a->sprite;
            mirror = 0;
            span = &hero_a->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&hero_a->sprite->flags)->mode = 0;
        }
        mode = &hero_a->mode;
        if (HERO_MODE_ACTIVE(*mode))
        {
            hero_a->state = 0;
            enter_finish_rebuild((struct Actor *)hero_a);
        }
    }
}

/* Steps hero A along its motion. When the motion is done it plays slot 0x2E, switches hero A to
   the 0xD action (in mode 1) if it is in one of the two active modes, and hands the state over to
   hero_a_stop_anim_if_active. */
void hero_a_step_slot_anim(struct HeroBody *body)
{
    struct Hero *heroA = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *heroBody = &heroA->body;

    step_motion((struct Actor *)heroBody);
    if ((heroA->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        if (HERO_MODE_ACTIVE(heroA->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0xD, 0x2000, 0);
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
        }
        body->state = hero_a_stop_anim_if_active;
    }
}

/* Steps hero B along its motion. When the motion is done it plays slot 0x2E, switches hero B to
   action 8 with image 0x204D (in mode 1) if it is in one of the two active modes, and hands the state
   over to hero_b_stop_anim_if_active. */
void hero_b_step_slot_anim(struct HeroBody *body)
{
    struct Hero *heroB = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroBody = &heroB->body;

    step_motion((struct Actor *)heroBody);
    if ((heroB->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x2E, -1);
        if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroBody, 8, 0x204D, 0);
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
        }
        body->state = hero_b_stop_anim_if_active;
    }
}

/* Hero A's pose animation: while its body is active on the field, play the stand action
 * (0x2000 when the hero has no pose, otherwise 0x204D) and set the sprite's mode to 1.
 * Then hand the body over to hero_a_go_to_b_target. */
void hero_a_anim_by_pose(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *hero_body = &hero->body;

    if (HERO_MODE_ACTIVE(hero->body.mode))
    {
        if (hero_body->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)hero_body, 4, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)hero_body, 4, 0x204D, 0);
        ((struct HeroSpriteBits *)&hero_body->sprite->flags)->mode = 1;
    }
    body->state = hero_a_go_to_b_target;
}

/* Hero B's state: advances its state-stack progress. Once its motion has reached the target
 * (HERO_FLAG_MOTION_DONE), a body that is active on the field plays action 0x205E and holds
 * the last frame; then the body hands over to hero_b_anim_on_sprite. */
void hero_b_advance_anim(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *hero_b = &hero->body;

    state_stack_advance_progress((struct Actor *)hero_b);
    if ((hero->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)hero_b, 0, 0x205E, 0);
            ((struct HeroSpriteBits *)&hero_b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_anim_on_sprite;
    }
}

/* Runs hero B's motion step. Once the motion is done (flag 0x20), a hero in
 * action mode 2 or 4 goes back to its standing sprite action, its mirror and
 * sprite mode are cleared, and the body moves on to hero_b_begin_step_16. */
void hero_b_stop_anim(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroBody = &hero->body;

    step_motion((struct Actor *)heroBody);
    if ((hero->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&heroBody->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 0;
        }
        body->state = hero_b_begin_step_16;
    }
}

/* Once hero A's current animation has finished, puts its sprite back on action 0 (unmirrored, mode 0)
 * and clears its state. `body` is unused: the state callbacks all take it. */
void hero_a_stop_anim_if_active(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;

    if ((heroA->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        sprite_set_action((struct SpriteObj *)heroA, 0, 0xFFFFFFFF, 0);
        ((struct HeroMirrorBits *)&heroA->sprite->mirror)->flip = 0;
        ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        heroA->state = 0;
    }
}

/* Stops hero B's animation when its sprite is flagged as finished (bit 3): plays action 0 with no
   argument, clears the sprite's mirror and mode bits, and drops the body's state handler. */
void hero_b_stop_anim_if_active(struct HeroBody *body)
{
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    if ((heroB->sprite->flags & 8) != 0)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0, 0xFFFFFFFF, 0);
        ((struct HeroMirrorBits *)&heroB->sprite->mirror)->flip = 0;
        ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 0;
        heroB->state = 0;
    }
}
