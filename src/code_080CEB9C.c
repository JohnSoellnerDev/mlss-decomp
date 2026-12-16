#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/key_state.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;

void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void state_stack_advance_progress(struct HeroBody *body);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void set_motion_start(struct HeroBody *body, u32 speed);
void hero_b_match_partner(struct HeroBody *body);
void hero_b_follow_tracked_place(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 col, u32 row);
void hero_b_anim_and_step_rate8(struct HeroBody *body);

extern struct KeyState gSys;

static inline void *tracked_obj(void)
{
    return gWorld->focus24C;
}

struct HeroBit0
{
    u8 bit0 : 1;
    u8 unk1 : 7;
} __attribute__((packed));

static inline void world_mode_or2(void)
{
    ((struct HeroWorldModeBits *)&gWorld->modeByte)->mode |= 2;
}

/* Previous progress within x and progress at least x (x clamped to 0..0x7FFF). */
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

/* Progress at least lo and previous progress within hi (both clamped, lo at most hi). */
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

/* Slow speed for the three body chains, layer 8 for every listed sprite. */
static inline void frames_slow(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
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

/* Full speed for the three body chains, layer 0x10 for every listed sprite. */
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

/* Hero A's child steps through a window: speed and layer changes at the first mark, a body part
   and the B key for hero B inside the window, the end mark, then hero B's pose or the next state. */
void hero_a_child_window_eb9c(struct HeroBody *body)
{
    struct HeroBody *hero_a;
    struct HeroBody *hero_b;
    struct HeroBody *partner;
    s32 step_end;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    u32 mode_bits;

    hero_a = &gWorld->heroA->body;
    hero_b = &gWorld->heroB->body;
    partner = body->partner;
    step_end = 0x4000;
    step_motion(hero_a->child);
    rate = (s16)hero_a->child->handle;
    lead24 = step_end - rate * 24;
    lead22 = step_end - (rate * 12 - rate) * 2;
    mid = lead22;
    step_end -= rate * 9;

    if (hero_a->child->progress < step_end)
    {
        ((struct HeroActiveBits *)&hero_a->child->flags)->active = 0;
    }

    if ((hero_a->child->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a->child, lead24))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_slow(hero_a, hero_b, partner);
        else
            frames_full(hero_a, hero_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(hero_a->child, mid, step_end))
    {
        set_body_part(hero_b, 2, 0, -0x28, 0);
        if ((gSys.unk3E & 2) != 0)
        {
            obj_free_parts(hero_b);
            world_mode_or2();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(hero_a, hero_b, partner);
                else
                    frames_full(hero_a, hero_b, partner);
                display_flush();
            }
            hero_a->child->unkAE &= 0xFFF;
            hero_a->child->unkAE |= 0x2000;
        }
    }

    if ((hero_a->child->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(hero_a->child, step_end))
    {
        world_mode_or2();
        hero_a->child->unkAE &= 0xFFF;
        hero_a->child->unkAE |= 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(hero_a, hero_b, partner);
        else
            frames_full(hero_a, hero_b, partner);
        display_flush();
        obj_free_parts(hero_b);
        goto after_zero;
    }

    if (hero_a->child->progress > step_end)
        goto after_zero;

    if ((gSys.unk3E & 2) == 0)
        goto after_zero;

    world_mode_or2();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) != 0)
        goto after_zero;

    hero_a->child->unkAE &= 0xFFF;
    hero_a->child->unkAE |= 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(hero_a, hero_b, partner);
    else
        frames_full(hero_a, hero_b, partner);
    display_flush();
    obj_free_parts(hero_b);

after_zero:
    {
        s32 timer_mode = hero_a->child->unkAE >> 12;

        if (timer_mode != 0 && step_in_window(hero_a->child, lead22, step_end) && timer_mode == 2)
        {
            if ((s32)(u32)hero_b->unkA4 <= 1)
            {
                hero_b->unkA4++;
                body_set_pose(1, hero_b, 0, -0x28);
            }
            else
            {
                body_set_pose(2, hero_b, 0, -0x28);
            }
            hero_a->state = 0;
            if ((hero_a->child->mode & 6) == 2 || (hero_a->child->mode & 6) == 4)
                hero_a->child->state = hero_b_anim_and_step_rate8;
            return;
        }
    }

    if ((hero_a->child->flags & 0x20) == 0)
        return;

    sprite_set_action(hero_a->child, 0, 0, 0);
    ((struct HeroBit0 *)&hero_a->child->flags)->bit0 = 1;
    ((struct HeroSpriteBits *)&hero_a->child->sprite->flags)->mode = 0;
    hero_a->child->unk75 = hero_b->unk75 - 1;
    set_slot_value(0x104, -1);
    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        sprite_set_action(hero_b, 0, 0x2065, 0);
        ((struct HeroSpriteBits *)&hero_b->sprite->flags)->mode = 0;
    }
    mode_bits = hero_b->mode & 6;
    if (mode_bits == 2 || mode_bits == 4)
    {
        hero_b->handle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 0x1E);
        hero_b->progress = 0;
        ((struct HeroActiveBits *)&hero_b->flags)->active = 0;
    }
    body->state = hero_b_follow_tracked_place;
}

/* Advances hero B's motion until it's done (flags bit 5). Then plays sound 0xA7 and, if hero B is in
   mode 2 or 4, gives it sprite action 0x2065 and starts it (speed 0x380) toward 16 pixels left of
   the tracked object's last position, its Y shifted by hero B's own Y; then moves on to
   hero_b_match_partner. */
void hero_b_follow_tracked_place(struct HeroBody *body)
{
    struct Hero *heroB = gWorld->heroB;
    struct HeroBody *bodyB = &heroB->body;
    s32 x;
    s32 y;

    state_stack_advance_progress(bodyB);
    if ((bodyB->flags & 0x20) != 0)
    {
        set_slot_value(0xA7, -1);
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            sprite_set_action(bodyB, 1, 0x2065, 0);
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            s32 ownY = bodyB->posY / 0x100;
            x = (s16)obj_last_x(tracked_obj()) - 0x10;
            y = (s16)obj_last_y(tracked_obj()) + ownY;
            place_targets(bodyB, x, y, 0, -1);
            set_motion_start(bodyB, 0x380);
        }
        body->state = hero_b_match_partner;
    }
}
