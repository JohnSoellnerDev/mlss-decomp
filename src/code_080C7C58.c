#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x11];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
};

struct HeroSpan
{
    s16 a;
    s16 b;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 poseIndex;
    u8 filler0EE[0xF6 - 0xEE];
    s16 unkF6;
    u8 filler0F8[0x111 - 0xF8];
    u8 flags111;
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    struct HeroBody *link; /* next entry when listed in World.nodes */
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    struct HeroBody *next;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x75 - 0x70];
    u8 unk75;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    s16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    u8 filler94[0xAC - 0x94];
    s16 step;
    u16 timer;
    s16 jitterX;
    s16 jitterY;
    u8 filler0B4[0xC3 - 0xB4];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

struct HeroNode
{
    struct HeroNode *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B;
    u8 flagsC;
    u8 filler0D;
    u8 byte0E;
    u8 filler0F[0x70 - 0x0F];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroNode *nodes;
};

extern struct World *gWorld;
extern u8 *gParty;
extern u8 gSys[];

void hero_a_jitter_step_alt_7d58(struct HeroBody *body);
void hero_a_pair_step_83f8(struct HeroBody *body);
void hero_a_clear_partner_flag_anim(struct HeroBody *body);
void set_motion_start(struct HeroBody *body, u32 speed);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void state_stack_advance_progress(struct HeroBody *body);
void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct WorldMode2Bits
{
    u8 lo2 : 2;
    u8 g23 : 2;
    u8 hi4 : 4;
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
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x33;
        p = p->next;
    }
    p = (struct HeroBody *)gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 3;
        p = p->link;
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
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->next;
    }
    p = (struct HeroBody *)gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
    }
}

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

/* Steps hero B's state stack and hero A's motion. Once hero B's flags bit 5 (active) is set: if hero A
 * is in mode 1 or 2 (mode bits 1-2), sends it to the partner's target point offset by the partner's
 * ofsX/ofsY/ofsZ plus (-10, +3, -21) pixels at speed 0x600, and plays action 4 of 0x2034 (looping)
 * when it still is; then keeps the low 12 bits of hero A's timer and goes on to
 * hero_a_jitter_step_alt_7d58. */
void hero_a_place_near_partner_if_b_active(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *a_body = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *b_body = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress(b_body);
    step_motion(a_body);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            x = partner->targetX / 256 + partner->ofsX - 10;
            y = partner->targetY / 256 + partner->ofsY + 3;
            z = partner->targetZ / 256 + partner->ofsZ - 21;
            place_targets(a_body, x, y, z, -1);
            set_motion_start(a_body, 0x600);
        }
        if ((a_body->mode & 6) == 2 || (a_body->mode & 6) == 4)
        {
            sprite_set_action(a_body, 4, 0x2034, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
        }
        a_body->timer = a_body->timer & 0xFFF;
        body->state = hero_a_jitter_step_alt_7d58;
    }
}

void set_body_part(struct HeroBody *body, u32 kind, s32 x, s32 y, s32 arg5);
void body_set_pose(u32 kind, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void hero_a_jitter_link_partner(struct HeroBody *body);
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

    hero_a = gWorld->heroA;
    a_body = &hero_a->body;
    b_body = &gWorld->heroB->body;
    partner = body->partner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion(a_body);
    rate = a_body->rate;
    lead_step = step_end - (((rate << 1) + rate) << 2);
    step_lo = a_body->jitterX * rate + step_end;
    step_end += a_body->jitterY * rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((a_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_step))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, step_lo, step_end))
    {
        set_body_part(a_body, 1, 0, 0x14, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, a_body, 0x14, -0x14);
            obj_free_parts(a_body);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(a_body, b_body, partner);
                else
                    frames_full(a_body, b_body, partner);
                display_flush();
            }
            a_body->timer = (a_body->timer & 0xFFF) | 0x2000;
        }
    }

    if ((a_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        a_body->timer = (a_body->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        display_flush();
        obj_free_parts(a_body);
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

    a_body->timer = (a_body->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(a_body, b_body, partner);
    else
        frames_full(a_body, b_body, partner);
    display_flush();
    obj_free_parts(a_body);
    body_set_pose(6, a_body, 0x14, -0x14);

after_zero:
    {
        /* a timer mode above 1 inside the window links to the partner */
        s32 timer_mode = a_body->timer >> 12;
        if (timer_mode != 0 && step_in_window(a_body, step_full, step_end) && timer_mode > 1)
        {
            a_body->timer &= 0xFFF;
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
            sprite_set_action(a_body, 5, 0x2034, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 0;
        }
        a_body->timer &= 0xFFF;
        body->state = hero_a_pair_step_83f8;
    }
}

void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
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

    hero_a = gWorld->heroA;
    a_body = &hero_a->body;
    b_body = &gWorld->heroB->body;
    partner = body->partner;
    step_end = 0x4000;
    step_full = 0x4000;
    step_motion(a_body);
    rate = a_body->rate;
    lead_step = step_end - (((rate << 1) + rate) << 2);
    step_lo = a_body->jitterX * rate + step_end;
    step_end += a_body->jitterY * rate;

    if (a_body->progress < step_end)
        ((struct HeroFlagBits *)&a_body->flags)->active = 0;

    if ((a_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, lead_step))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(a_body, step_lo, step_end))
    {
        set_body_part(a_body, 1, 0, 0x14, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, a_body, 0x14, -0x14);
            obj_free_parts(a_body);
            world_mode_set_bit4();
            if (!world_mode_bit3())
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(a_body, b_body, partner);
                else
                    frames_full(a_body, b_body, partner);
                display_flush();
            }
            a_body->timer = (a_body->timer & 0xFFF) | 0x2000;
        }
    }

    if ((a_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a_body, step_end))
    {
        world_mode_set_bit4();
        a_body->timer = (a_body->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        display_flush();
        obj_free_parts(a_body);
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

    a_body->timer = (a_body->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(a_body, b_body, partner);
    else
        frames_full(a_body, b_body, partner);
    display_flush();
    obj_free_parts(a_body);
    body_set_pose(6, a_body, 0x14, -0x14);

after_zero:
    {
        /* a timer mode above 1 inside the window links to the partner */
        s32 timer_mode = a_body->timer >> 12;
        if (timer_mode != 0 && step_in_window(a_body, step_full, step_end) && timer_mode > 1)
        {
            a_body->timer &= 0xFFF;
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
        resolve_contact_action(a_body, partner, 0, 0, 0x0403048B);
        a_body->count++;
        if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2) != 0)
        {
            fx_x = partner->targetX / 0x100 + partner->ofsX + 4;
            fx_y = partner->targetY / 0x100 + partner->ofsY;
            effect_spawn_at(0x70B, fx_x, fx_y, 0x18, partner);
        }
        body->state = hero_a_clear_partner_flag_anim;
    }
}
