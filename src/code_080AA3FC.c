#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_cc_bits.h"
#include "struct/key_state.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct WorldFlagsCBits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)
/* HeroBody.flags: set by state_stack_advance_progress once progress passes 0x3FFF */
#define HERO_MOTION_DONE 0x20

extern struct World *gWorld;
extern struct KeyState gSys;

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 1;
}

static inline u32 world_mode_bit3(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~1) != 0;
}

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

/* Half frame values (0x80) for the three body chains, layer 8 for every listed sprite. */
static inline void frames_half(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 8;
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
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->next;
    }
}

void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void hero_pair_place_action_both(void);

void step_motion_scaled(struct HeroBody *body);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);
void set_cur_flags_both(u32 value);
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

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    full_progress = 0x4000;
    lead_step_5 = 0x4000;
    step_motion_scaled(body_a);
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
            frames_half(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, lead_step_5, end))
    {
        set_body_part(body_a, 1, -0x14, 0x14, 0);
        if ((gSys.unk3E & 1) != 0)
        {
            body_set_pose(2, body_a, -0x2A, 0x14);
            obj_free_parts(body_a);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(body_a, body_b, partner);
                else
                    frames_full(body_a, body_b, partner);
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
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_a);
        goto after_zero;
    }

    if (body_a->progress > end)
        goto after_zero;

    if ((gSys.unk3E & 1) == 0)
    {
        if ((gSys.unk3E & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_a);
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
            link_result = resolve_contact_action(body_a, partner, 0, 0, contact_action);
            body_a->count++;
            if (!(contact_action & 0x10000) && link_result == 1)
            {
                obj_slot_update(body_a);
                return;
            }
            if (timer_mode > 1)
                effect_spawn_at(0x2E47, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, partner);
            else
                effect_spawn_at(0x70B, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, partner);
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
            sprite_set_action(body_a, 7, 0x2030, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 5, 0x205F, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
    }

    if ((body_a->flags & HERO_MOTION_DONE) != 0)
        body->state = (void (*)(struct HeroBody *))hero_pair_place_action_both;
}
