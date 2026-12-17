#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_node.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/jitter_place.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"

extern struct World *gWorld;
extern u8 *gParty;
extern u8 gSys[];


/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 1;
}

static inline u32 world_mode_bit3(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~1) != 0;
}

/* Steps hero B's state stack and hero A's motion. Once hero B's flags bit 5 (active) is set: if hero A
 * is in mode 1 or 2 (mode bits 1-2), sends it to the partner's target point offset by the partner's
 * ofsX/ofsY/ofsZ plus (-10, +3, -21) pixels at speed 0x600, and plays action 4 of 0x2034 (looping)
 * when it still is; then keeps the low 12 bits of hero A's timer and goes on to
 * hero_a_jitter_step_alt_7d58. */
void hero_a_place_near_partner_if_b_active(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *a_body = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *b_body = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress((struct Actor *)b_body);
    step_motion((struct Actor *)a_body);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            x = partner->targetX / 256 + partner->ofsX - 10;
            y = partner->targetY / 256 + partner->ofsY + 3;
            z = partner->targetZ / 256 + partner->ofsZ - 21;
            place_targets((struct Actor *)a_body, x, y, z, -1);
            set_motion_start((struct Actor *)a_body, 0x600);
        }
        if ((a_body->mode & 6) == 2 || (a_body->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)a_body, 4, 0x2034, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
        }
        a_body->unkAE = a_body->unkAE & 0xFFF;
        body->state = hero_a_jitter_step_alt_7d58;
    }
}

/* Hero A jitter step (the alternate layout): the step window is widened by the jitter
   offsets; B key or A key inside it sets the pose and the timer, a reached step ends it,
   and the link to the partner (or the pair step) comes next. */
void hero_a_jitter_step_alt_7d58(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_full;
    s32 rate;
    s32 lead_step;
    s32 step_lo;
    void (*fn)(struct HeroBody *);

    hero_a = gWorld->slots[HERO_SLOT_A];
    a_body = &hero_a->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion((struct Actor *)a_body);
    rate = (s16)a_body->handle;
    lead_step = step_end - (((rate << 1) + rate) << 2);
    step_lo = a_body->jitterX * rate + step_end;
    step_end += a_body->jitterY * rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((a_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_step))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_20(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, step_lo, step_end))
    {
        set_body_part((struct SpriteObj *)a_body, 1, 0, 0x14, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, a_body, 0x14, -0x14);
            obj_free_parts((struct SpriteObj *)a_body);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(a_body, b_body, partner);
                else
                    body_speed_100(a_body, b_body, partner);
                display_flush();
            }
            a_body->unkAE = (a_body->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((a_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        a_body->unkAE = (a_body->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (a_body->progress > step_end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    a_body->unkAE = (a_body->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a_body);
    body_set_pose(6, a_body, 0x14, -0x14);

after_zero:
    {
        /* a timer mode above 1 inside the window links to the partner */
        s32 timer_mode = a_body->unkAE >> 12;
        if (timer_mode != 0 && step_in_window(a_body, step_full, step_end) && timer_mode > 1)
        {
            a_body->unkAE &= 0xFFF;
            fn = hero_a_jitter_link_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((a_body->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action((struct SpriteObj *)a_body, 5, 0x2034, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
        }
        a_body->unkAE &= 0xFFF;
        body->state = hero_a_pair_step_83f8;
    }
}

/* Hero A pair step: the step window is widened by the jitter offsets; the B key or A key
   inside it sets the pose and the timer, a reached step ends it, and a timer mode above 1
   links to the partner. Otherwise the A hero's contact is resolved and the partner flag
   is cleared, with a spark effect when the partner has the matching flags. */
void hero_a_pair_step_83f8(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *a_body;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_end;
    s32 step_full;
    s32 rate;
    s32 lead_step;
    s32 step_lo;
    s32 fx_x;
    s32 fx_y;
    void (*fn)(struct HeroBody *);

    hero_a = gWorld->slots[HERO_SLOT_A];
    a_body = &hero_a->body;
    b_body = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion((struct Actor *)a_body);
    rate = (s16)a_body->handle;
    lead_step = step_end - (((rate << 1) + rate) << 2);
    step_lo = a_body->jitterX * rate + step_end;
    step_end += a_body->jitterY * rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((a_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_step))
    {
        if ((gWorld->flagsC & 8) != 0)
            body_speed_20(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, step_lo, step_end))
    {
        set_body_part((struct SpriteObj *)a_body, 1, 0, 0x14, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, a_body, 0x14, -0x14);
            obj_free_parts((struct SpriteObj *)a_body);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    body_speed_100(a_body, b_body, partner);
                else
                    body_speed_100(a_body, b_body, partner);
                display_flush();
            }
            a_body->unkAE = (a_body->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((a_body->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        a_body->unkAE = (a_body->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            body_speed_100(a_body, b_body, partner);
        else
            body_speed_100(a_body, b_body, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)a_body);
        goto after_zero;
    }

    if (a_body->progress > step_end)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    a_body->unkAE = (a_body->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        body_speed_100(a_body, b_body, partner);
    else
        body_speed_100(a_body, b_body, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)a_body);
    body_set_pose(6, a_body, 0x14, -0x14);

after_zero:
    {
        /* a timer mode above 1 inside the window links to the partner */
        s32 timer_mode = a_body->unkAE >> 12;
        if (timer_mode != 0 && step_in_window(a_body, step_full, step_end) && timer_mode > 1)
        {
            a_body->unkAE &= 0xFFF;
            fn = hero_a_jitter_link_partner;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((a_body->flags & 0x20) != 0)
    {
        ((struct HeroCcBits *)&a_body->cc)->low = 0;
        a_body->scale = 0x100;
        resolve_contact_action((struct PartnerObj *)a_body, (struct PartnerObj *)partner, 0, 0, 0x0403048B);
        a_body->count++;
        if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
        {
            fx_x = partner->targetX / 0x100 + partner->ofsX + 4;
            fx_y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x70B, fx_x, fx_y, 0x18, (struct ActorObj *)partner);
        }
        body->state = hero_a_clear_partner_flag_anim;
    }
}
