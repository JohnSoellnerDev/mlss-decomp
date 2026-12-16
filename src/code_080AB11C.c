#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/key_state.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;
extern struct KeyState gSys;

void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void hero_a_on_partner(struct HeroBody *body);
void hero_a_link_to_partner_fx(struct HeroBody *body);

/* World mode bits 4-5: set bit 5. */
static inline void world_mode_or2(void)
{
    ((struct HeroWorldModeBits *)&gWorld->modeByte)->mode |= 2;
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

/* Window frame values for the three body chains, layer 3 for every listed sprite. */
static inline void frames_win(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 3;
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

    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    step_motion(body_a);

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
            frames_win(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_a, stepNear, stepEnd))
    {
        set_body_part(body_b, 2, 0x18, 0, 0);
        if ((gSys.unk3E & 2) != 0)
        {
            body_set_pose(1, body_b, 0x2E, 0);
            obj_free_parts(body_b);
            world_mode_or2();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) == 0)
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

    if (step_reached(body_a, stepEnd))
    {
        world_mode_or2();
        body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_b);
        goto after_zero;
    }

    if (body_a->progress > stepEnd)
        goto after_zero;

    if ((gSys.unk3E & 3) == 0)
        goto after_zero;

    world_mode_or2();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~2) != 0)
        goto after_zero;

    body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_b);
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
        place_targets(body_a, partner->targetX / 0x100 + partner->ofsX - 8, partner->targetY / 0x100 + partner->ofsY,
                      partner->targetZ / 0x100 + partner->ofsZ - 8, -1);
        if (partner == &((struct Hero *)partner->data)->body)
            height = partner->ofsZ;
        else
        {
            find_frame_entry(partner, 0);
            height = partner->unk47;
        }
        height += partner->targetZ / 0x100;
        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x1000, height * height / 0x40 + 0x40);
        body_a->height = height;
        set_motion_offsets(body_a, 0x600);
    }
    modeBits = body_a->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action(body_a, 0xC, 0x2000, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    modeB = body_b->mode & 6;
    if (modeB == 2 || modeB == 4)
    {
        sprite_set_action(body_b, 7, 0x205F, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body->state = hero_a_link_to_partner_fx;
}
