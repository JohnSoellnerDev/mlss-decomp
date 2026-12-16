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
#include "struct/world_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;
extern struct KeyState gSys;

void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void start_action_4(struct HeroBody *body);
void hero_a_pick_partner(struct HeroBody *body);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);
void obj_free_parts(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);

/* HeroBody.mode bits 1-2: 2 or 4 means the body is drawn. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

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

static inline void world_mode_set_bit5(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2_or_more(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~2) != 0;
}

void hero_pair_settle(void);
void hero_a_place_at_b(struct HeroBody *body);
void hero_a_join_b(struct HeroBody *body);
void hero_b_step_frames_7954(struct HeroBody *body);
void hero_b_settle_on_partner(struct HeroBody *body);
void hero_a_follow_b(struct HeroBody *body);
void hero_pair_link_fx(struct HeroBody *body);
void hero_pair_settle_b(struct HeroBody *body);
void hero_pair_confirm_85ec(struct HeroBody *body);

void hero_b_pair_finish(struct HeroBody *body);
void hero_b_place_at_target(struct HeroBody *body);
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

    a = &gWorld->heroA->body;
    b = &gWorld->heroB->body;
    partner = body->partner;
    end = 0x4000;
    step_motion(b);

    if ((partner->mode & 6) == 6)
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a, b, partner);
        else
            frames_full(a, b, partner);
        display_flush();
        if (HERO_MODE_ACTIVE(b->mode))
            b->state = hero_b_pair_finish;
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
        if ((gWorld->flagsC & 8) != 0)
            frames_win(a, b, partner);
        else
            frames_full(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, lead8, end))
    {
        set_body_part(b, 2, 0x18, 0, 0);
        if ((gSys.unk3E & 2) != 0)
        {
            body_set_pose(2, b, 0x2E, 0);
            obj_free_parts(b);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(a, b, partner);
                else
                    frames_full(a, b, partner);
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
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a, b, partner);
        else
            frames_full(a, b, partner);
        display_flush();
        obj_free_parts(b);
        goto after_zero;
    }

    if (b->progress > end)
        goto after_zero;

    if ((gSys.unk3E & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    b->unkAE = (b->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(a, b, partner);
    else
        frames_full(a, b, partner);
    display_flush();
    obj_free_parts(b);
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
            link = resolve_contact_action(b, partner, 0, 0, cb);
            b->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update(b);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E29, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, partner);
            else
                effect_spawn_at(0x6E3, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, partner);
            b->unkAE &= 0xFFF;
            ((struct HeroFlagBits *)&b->flags)->active = 1;
        }
    }

    if ((b->flags & 0x20) != 0)
    {
        set_slot_value(0x55, -1);
        if (HERO_MODE_ACTIVE(b->mode))
        {
            sprite_set_action(b, 7, 0x204D, 0);
            ((struct HeroSpriteBits *)&b->sprite->flags)->mode = 1;
        }
        body->state = hero_b_place_at_target;
    }
}
