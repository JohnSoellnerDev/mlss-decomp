#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    s16 scale;
    u8 filler8[0x11 - 0x08];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 pose;
};

struct HeroSpan
{
    s16 a;
    s16 b;
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 flip : 1;
    u8 unk7 : 1;
};

struct HeroBody
{
    struct HeroBody *link; /* next entry when listed in World.sprites */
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
    struct HeroBody *chain;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u8 filler50[0x76 - 0x50];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA;
    s16 spanB;
    u8 filler88[0x92 - 0x88];
    s16 height;
    s32 arcDist;  /* the jump's arc: the mark in progress units is arcTotal * 0x4000 / arcDist */
    s32 arcTotal;
    u8 filler9C[0xAC - 0x9C];
    s16 step;
    u16 timer;
    u8 filler0B0[0xC3 - 0xB0];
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

struct SpriteListItem
{
    struct SpriteListItem *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
};

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B[0x0C - 0x0B];
    u8 flags;
    u8 filler0D[0x70 - 0x0D];
    struct Hero *heroA;
    struct Hero *heroB;
    struct SpriteListItem *sprites;
};

extern struct World *gWorld;

struct WorldFlagBits
{
    u8 unk0 : 6;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
};

struct KeyState
{
    u8 filler0[0x3E];
    u16 pressed;
};

extern struct KeyState gSys;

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

/* Step length within x and progress at least x (x clamped to 0..0x7FFF). */
static inline u32 step_reached(struct HeroBody *a, s32 x)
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

/* step_reached with the early exit going straight to the end. */
static inline u8 step_reached_2(struct HeroBody *a, s32 x)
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

/* Dim frame values for the three body chains, layer 4 for every listed sprite. */
static inline void frames_dim(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;
    struct SpriteListItem *s;

    for (p = a; p != 0; p = p->chain)
        p->frame = 0x4C;
    for (p = b; p != 0; p = p->chain)
        p->frame = 0x4C;
    for (p = partner; p != 0; p = p->chain)
        p->frame = 0x4C;
    for (s = gWorld->sprites; s != 0; s = s->next)
        if (s->sprite != 0)
            s->sprite->frame = 4;
}

/* Full frame values for the three body chains, layer 0x10 for every listed sprite. */
static inline void frames_full(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;
    struct SpriteListItem *s;

    p = a;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    s = gWorld->sprites;
    while (s != 0)
    {
        if (s->sprite != 0)
            s->sprite->frame = 0x10;
        s = s->next;
    }
}

/* Half frame values (0x80) for the three body chains, layer 8 for every listed sprite. */
static inline void frames_half(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->chain;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->chain;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->chain;
    }
    p = (struct HeroBody *)gWorld->sprites;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 8;
        p = p->link;
    }
}

/* frames_dim with one list pointer for all four lists. */
static inline void frames_dim_1(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->chain;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->chain;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->chain;
    }
    p = (struct HeroBody *)gWorld->sprites;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 4;
        p = p->link;
    }
}

/* frames_full with one list pointer for all four lists. */
static inline void frames_full_1(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x100;
        p = p->chain;
    }
    p = (struct HeroBody *)gWorld->sprites;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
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

static inline void world_mode_set_bit4(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 1;
}

/* Bits 2-3 of the world's mode byte other than those in key are set. */
static inline u32 world_mode_other_keys(u32 key)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~key) != 0;
}

/* step_reached without the clamps, for a mark already in range. */
static inline u8 step_reached_at(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (a->step > x)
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

/* step_reached with the upper clamp only. */
static inline u32 step_reached_hi(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->step > x)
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

/* Where on the jump's arc (in progress units, 0x4000 = landing) the mark at total out of dist is. */
static inline s32 arc_mark(s32 dist, s32 total)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(total << 14, dist);
}

/* HeroBody.mode bits 1-2 are 2 or 4 while the body is on the field */
#define BODY_ON_FIELD(body) (((body)->mode & 6) == 2 || ((body)->mode & 6) == 4)

/* HeroBody.flags: the motion started with place_targets has arrived */
#define BODY_MOTION_DONE 0x20

void step_motion_scaled(struct HeroBody *body);
void set_slot_value(u32 id, s32 value);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_speed_aux(struct HeroBody *body, u32 speed, u32 aux);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void set_cur_flags_both(u32 value);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
u32 find_frame_entry(struct HeroBody *obj, u32 index);
void step_motion(struct HeroBody *body);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
void start_action_4(struct HeroBody *body);
s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);
void obj_free_parts(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);

void hero_b_go_to_a_speed(struct HeroBody *body);
void hero_b_step_scaled_flags(struct HeroBody *body);
void hero_b_go_to_partner_height_2(struct HeroBody *body);
void hero_b_arrive_59a8(struct HeroBody *body);
void hero_b_step_done_6274(struct HeroBody *body);
void hero_a_go_to_b_target(struct HeroBody *body);
void hero_pair_anim_set(struct HeroBody *body);
void hero_b_go_to_partner_aux(struct HeroBody *body);
void hero_b_step_to_partner_6da0(struct HeroBody *body);

/*
 * Sends hero B, from standstill and speeding up (accel 0xB3), to hero A's target point plus
 * hero A's offsets, 0x10 below hero A's height, in action 6. Then hands over to
 * hero_b_step_scaled_flags.
 */
void hero_b_go_to_a_speed(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;
    s32 x;
    s32 y;
    s32 z;

    /* mode bits 1-2 are 2 or 4 while the body is on the field */
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        x = body_a->targetX / 0x100 + body_a->ofsX;
        y = body_a->targetY / 0x100 + body_a->ofsY;
        z = body_a->targetZ / 0x100 + body_a->ofsZ - 0x10;
        place_targets(body_b, x, y, z, -1);
        set_motion_speed_aux(body_b, 0, 0xB3);
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        /* pose -1 and -2 pick each hero's own sprite set */
        if (body_b->data->pose == -1)
            sprite_set_action(body_b, 6, 0x2000, 0);
        else
            sprite_set_action(body_b, 6, 0x204D, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body_b->timer = body_b->timer & 0xFFF;
    body->state = hero_b_step_scaled_flags;
}

/* Step length within x and progress at least x (x clamped to 0x7FFF). */
static inline u32 step_reached_max(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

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

/* step_reached_max with an early exit: the label in front of the progress test keeps its
   address from being derived from the step address. */
static inline u32 step_reached_max_exit(struct HeroBody *a, s32 x)
{
    u32 r;
    s32 t;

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

void hero_b_step_scaled_flags(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct Hero *hero_a = world->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = world->heroB;
    struct HeroBody *body_b = &hero_b->body;
    s32 z;
    s32 ofs_z;
    s32 limit_a = 0x4000;
    s32 limit_b = 0x4000;

    step_motion_scaled(body_b);
    z = body_b->posZ / 0x100;
    ofs_z = hero_a->body.ofsZ;
    if (z < ofs_z)
    {
        if (body_a->sprite->scale == 0x100)
        {
            set_slot_value(0x7C, -1);
            if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
            {
                sprite_set_action(body_b, 1, 0x2060, 0);
                ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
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
        effect_spawn_at(0x2F7D, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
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
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->partner;
    s32 term;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    /* sprite flags bit 3: the animation has finished */
    if ((body_b->sprite->flags & 8) != 0)
    {
        set_slot_value(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = target->targetX / 0x100 + target->ofsX;
            y = target->targetY / 0x100 + target->ofsY;
            z = target->targetZ / 0x100 + target->ofsZ;
            place_targets(body_b, x, y, z, -1);
            /* the target's own body uses its offset, a part its current frame */
            if (target == (struct HeroBody *)((u8 *)target->data + 8))
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry(target, 0);
                height = target->unk47;
            }
            /* + targetZ / 0x100 */
            term = target->targetZ;
            if (term < 0)
                term += 0xFF;
            height += term >> 8;
            /* the jump's peak: the target's height plus 10000 / (height^2 / 0x40 + 100) */
            term = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x2710, (height * height) / 64 + 0x64);
            height += term;
            body_b->height = height;
            set_motion_offsets(body_b, 0x600);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->pose == -1)
                sprite_set_action(body_b, 5, 0x2000, 0);
            else
                sprite_set_action(body_b, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_b_arrive_59a8;
    }
}

void hero_a_anim_by_pose(struct HeroBody *body);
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

    hero_a = gWorld->heroA;
    a = &hero_a->body;
    b = &gWorld->heroB->body;
    partner = body->partner;
    step_motion(b);

    scale = a->sprite->scale;
    if (a->sprite->scale <= 0xFF)
    {
        a->sprite->scale = scale + 0x10;
        if (a->sprite->scale > 0xFF)
        {
            a->sprite->scale = 0x100;
            if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
            {
                s32 x = ((partner->targetX + a->targetX) / 0x100 + partner->ofsX) / 2;
                s32 y = ((partner->targetY + a->targetY) / 0x100 + partner->ofsY) / 2;

                place_targets(a, x, y, 0, -1);
                set_motion_start(a, 0x400);
            }
            if (BODY_ON_FIELD(a))
            {
                struct HeroSprite *sprite;
                s16 *jumpX;
                s32 mirror;

                if (a->data->pose == -1)
                    sprite_set_action(a, 0, 0x2002, 0);
                else
                    sprite_set_action(a, 0, 0x204F, 0);
                sprite = a->sprite;
                mirror = 0;
                jumpX = &a->spanA;
                if (!(jumpX[0] < jumpX[1]))
                    mirror = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
                ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 0;
            }
            if (BODY_ON_FIELD(a))
            {
                a->state = 0;
                enter_finish_rebuild(a);
            }
        }
    }

    if (step_reached_at(b, arc_mark(b->arcDist, b->arcTotal)) && BODY_ON_FIELD(b))
    {
        if (b->data->pose == -1)
            sprite_set_action(b, 6, 0x2000, 0);
        else
            sprite_set_action(b, 6, 0x204D, 0);
        ((struct HeroSpriteBits *)&b->sprite->flags)->mode = 1;
    }

    end = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(b->arcTotal << 14, b->arcDist);
    rate = (s16)b->rate;
    lead4 = end - rate * 4;
    near = end - rate * 2;
    lead2 = near;
    end += rate * 10;

    if (b->progress < end)
        ((struct HeroFlagBits *)&b->flags)->active = 0;

    if ((b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, lead4))
    {
        if ((gWorld->flags & 8) != 0)
            frames_dim_1(a, b, partner);
        else
            frames_full_1(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, near, end))
    {
        set_body_part(a, 1, 0, -0x22, 0);
        if ((gSys.pressed & 1) != 0)
        {
            body_set_pose(1, a, -0x16, -0x22);
            obj_free_parts(a);
            world_mode_set_bit4();
            if (!world_mode_other_keys(1))
            {
                if ((gWorld->flags & 8) != 0)
                    frames_full_1(a, b, partner);
                else
                    frames_full_1(a, b, partner);
                display_flush();
            }
            b->timer = (b->timer & 0xFFF) | 0x2000;
        }
    }

    if ((b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, end))
    {
        world_mode_set_bit4();
        b->timer = (b->timer & 0xFFF) | 0x1000;
        if ((gWorld->flags & 8) != 0)
            frames_full_1(a, b, partner);
        else
            frames_full_1(a, b, partner);
        display_flush();
        obj_free_parts(a);
        goto after_zero;
    }

    if (b->progress > end)
        goto after_zero;

    if ((gSys.pressed & 1) == 0)
    {
        if ((gSys.pressed & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_other_keys(1))
        goto after_zero;

    b->timer = (b->timer & 0xFFF) | 0x1000;
    if ((gWorld->flags & 8) != 0)
        frames_full_1(a, b, partner);
    else
        frames_full_1(a, b, partner);
    display_flush();
    obj_free_parts(a);
    body_set_pose(6, a, -0x16, -0x22);

after_zero:
    {
        s32 tmode = b->timer >> 12;

        if (tmode != 0 && step_in_window(b, lead2, end) && tmode > 1)
        {
            void (*fn)(struct HeroBody *);

            b->timer &= 0xFFF;
            fn = hero_a_anim_by_pose;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (step_reached_1(b, near) && BODY_ON_FIELD(a))
    {
        sprite_set_action(a, 1, 0x2031, 0);
        ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 1;
    }

    if (b->progress >= end)
    {
        if (BODY_ON_FIELD(a))
        {
            sprite_set_action(a, 0, -1, 0);
            ((struct HeroMirrorBits *)&a->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 0;
        }
        b->timer &= 0xFFF;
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

    a = &gWorld->heroA->body;
    b = &gWorld->heroB->body;
    partner = body->partner;
    end = 0x4000;
    step_motion(b);

    if (step_reached_1(b, end))
    {
        set_slot_value(0x55, -1);
        if (BODY_ON_FIELD(b))
        {
            sprite_set_action(b, 7, 0x2060, 0);
            ((struct HeroSpriteBits *)&b->sprite->flags)->mode = 0;
        }
    }

    rate = (s16)b->rate;
    lead10 = rate * -10 + 0x4000;
    lead7 = rate * -7 + 0x4000;
    full = 0x4000;
    end = full + rate * 5;

    if (b->progress < end)
        ((struct HeroFlagBits *)&b->flags)->active = 0;

    if ((b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, lead10))
    {
        if ((gWorld->flags & 8) != 0)
            frames_half(a, b, partner);
        else
            frames_full_1(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, lead7, end))
    {
        set_body_part(b, 2, 0x18, 0, 0);
        if ((gSys.pressed & 2) != 0)
        {
            body_set_pose(1, b, -0x2A, 0);
            obj_free_parts(b);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flags & 8) != 0)
                    frames_full_1(a, b, partner);
                else
                    frames_full_1(a, b, partner);
                display_flush();
            }
            b->timer = (b->timer & 0xFFF) | 0x2000;
        }
    }

    if ((b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, end))
    {
        world_mode_set_bit5();
        b->timer = (b->timer & 0xFFF) | 0x1000;
        if ((gWorld->flags & 8) != 0)
            frames_full_1(a, b, partner);
        else
            frames_full_1(a, b, partner);
        display_flush();
        obj_free_parts(b);
        goto after_zero;
    }

    if (b->progress > end)
        goto after_zero;

    if ((gSys.pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    b->timer = (b->timer & 0xFFF) | 0x1000;
    if ((gWorld->flags & 8) != 0)
        frames_full_1(a, b, partner);
    else
        frames_full_1(a, b, partner);
    display_flush();
    obj_free_parts(b);
    body_set_pose(6, b, -0x2A, 0);

after_zero:
    {
        s32 tmode = b->timer >> 12;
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
                effect_spawn_at(0x6F7, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, partner);
            b->timer &= 0xFFF;
            ((struct HeroFlagBits *)&b->flags)->active = 1;
        }
    }

    if ((b->flags & BODY_MOTION_DONE) == 0)
        return;

    if (BODY_ON_FIELD(a))
    {
        place_targets(a, a->data->targetX / 0x100, a->data->targetY / 0x100, a->data->targetH / 0x100, -1);
        set_motion_start(a, 0x300);
    }
    if (BODY_ON_FIELD(a))
    {
        if (a->data->pose == -1)
            sprite_set_action(a, 0, 0x2002, 0);
        else
            sprite_set_action(a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&a->sprite->mirror)->flip =
            ((struct HeroSpan *)&a->spanA)->a >= ((struct HeroSpan *)&a->spanA)->b;
        ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 0;
    }
    if (BODY_ON_FIELD(a))
    {
        a->state = 0;
        enter_finish_rebuild(a);
    }
    set_slot_value(0x2B, -1);
    if (BODY_ON_FIELD(b))
    {
        place_targets(b, b->data->targetX / 0x100, b->data->targetY / 0x100, b->data->targetH / 0x100, -1);
        b->height = b->targetZ / 0x100 + 0x28;
        set_motion_offsets(b, 0x7CC);
    }
    if (BODY_ON_FIELD(b))
    {
        b->state = 0;
        start_action_4(b);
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
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;
    s32 x;
    s32 y;
    s32 z;

    /* sprite flags bit 3: the animation has finished */
    if ((body_a->sprite->flags & 8) != 0)
    {
        effect_spawn_at(0x2FAC, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            x = body_b->targetX / 0x100 + body_b->ofsX;
            y = body_b->targetY / 0x100 + body_b->ofsY;
            z = body_b->targetZ / 0x100;
            place_targets(body_a, x, y, z, -1);
            set_motion_speed_aux(body_a, 0x600, 0);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            /* pose -1 and -2 pick each hero's own sprite set */
            if (body_a->data->pose == -1)
                sprite_set_action(body_a, 5, 0x2000, 0);
            else
                sprite_set_action(body_a, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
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
    struct HeroBody *body_a = &world->heroA->body;
    struct HeroBody *body_b = &world->heroB->body;

    step_motion_scaled(body_a);
    if ((body_a->flags & BODY_MOTION_DONE) != 0)
    {
        set_slot_value(0xAE, -1);
        if (BODY_ON_FIELD(body_a))
        {
            sprite_set_action(body_a, 2, 0x2031, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (BODY_ON_FIELD(body_b))
        {
            sprite_set_action(body_b, 2, 0x2060, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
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
    struct HeroBody *body_b = &world->heroB->body;
    struct HeroBody *target = body->partner;
    s32 x;
    s32 y;
    s32 z;

    /* sprite flags bit 3: the animation has finished */
    if ((body_b->sprite->flags & 8) != 0)
    {
        set_slot_value(0xA7, -1);
        /* mode bits 1-2 are 2 or 4 while the body is on the field */
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            x = target->targetX / 0x100 + target->ofsX;
            y = target->targetY / 0x100 + target->ofsY;
            z = target->targetZ / 0x100 + target->ofsZ;
            place_targets(body_b, x, y, z, -1);
            set_motion_speed_aux(body_b, 0, 0x200);
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_b_step_to_partner_6da0;
    }
}

s32 resolve_contact_action(struct HeroBody *body, struct HeroBody *partner, u32 a, u32 b, u32 cb);
void obj_slot_update(struct HeroBody *obj);
void obj_free_parts(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void hero_pair_settle(struct HeroBody *body);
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

    a = &gWorld->heroA->body;
    hero_b = gWorld->heroB;
    b = &hero_b->body;
    partner = body->partner;
    near = 0x4000;
    lead10 = 0x4000;
    end = 0x4000;
    step_motion_scaled(b);
    a->posX = b->posX;
    a->posY = b->posY;
    a->posZ = b->posZ;

    if (step_reached_1(b, end))
    {
        set_slot_value(0x55, -1);
        if (BODY_ON_FIELD(a))
        {
            sprite_set_action(a, 3, 0x2031, 0);
            ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 0;
        }
        if (BODY_ON_FIELD(b))
        {
            sprite_set_action(b, 3, 0x2060, 0);
            ((struct HeroSpriteBits *)&b->sprite->flags)->mode = 0;
        }
    }
    if (step_reached_2(b, near))
        set_cur_flags_both(0x40000000);
    if (step_reached_1(b, end))
        set_cur_flags_both(0x40000000);
    ((struct WorldFlagBits *)&gWorld->flags)->bit6 = 1;

    rate = (s16)b->rate;
    lead10 = -(((rate << 2) + rate) << 1) + 0x4000;
    near = 0x4000 - rate * 6;
    end = rate * 6 + 0x4000;
    full = 0x4000;

    if (b->progress < end)
        ((struct HeroFlagBits *)&b->flags)->active = 0;

    if ((b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, lead10))
    {
        if ((gWorld->flags & 8) != 0)
            frames_dim_1(a, b, partner);
        else
            frames_full_1(a, b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b, near, end))
    {
        set_body_part(b, 2, 0x18, 0, 0);
        if ((gSys.pressed & 2) != 0)
        {
            body_set_pose(2, b, -0x2A, 0);
            obj_free_parts(b);
            world_mode_set_bit5();
            if (!world_mode_bit2_or_more())
            {
                if ((gWorld->flags & 8) != 0)
                    frames_full_1(a, b, partner);
                else
                    frames_full_1(a, b, partner);
                display_flush();
            }
            b->timer = (b->timer & 0xFFF) | 0x2000;
        }
    }

    if ((b->timer >> 12) != 0)
        goto after_zero;

    if (step_reached_1(b, end))
    {
        world_mode_set_bit5();
        b->timer = (b->timer & 0xFFF) | 0x1000;
        if ((gWorld->flags & 8) != 0)
            frames_full_1(a, b, partner);
        else
            frames_full_1(a, b, partner);
        display_flush();
        obj_free_parts(b);
        goto after_zero;
    }

    if (b->progress > end)
        goto after_zero;

    if ((gSys.pressed & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2_or_more())
        goto after_zero;

    b->timer = (b->timer & 0xFFF) | 0x1000;
    if ((gWorld->flags & 8) != 0)
        frames_full_1(a, b, partner);
    else
        frames_full_1(a, b, partner);
    display_flush();
    obj_free_parts(b);
    body_set_pose(6, b, -0x2A, 0);

after_zero:
    {
        s32 tmode = b->timer >> 12;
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
            link = resolve_contact_action(b, partner, 0, 0, cb);
            b->count++;
            if (!(cb & 0x10000) && link == 1)
            {
                obj_slot_update(b);
                return;
            }
            if (tmode > 1)
                effect_spawn_at(0x2E47, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, partner);
            else
                effect_spawn_at(0x70B, b->posX / 0x100, b->posY / 0x100, b->posZ / 0x100, partner);
            b->timer &= 0xFFF;
            ((struct HeroFlagBits *)&b->flags)->active = 1;
        }
    }

    ((struct WorldFlagBits *)&gWorld->flags)->bit6 = 0;
    if ((b->flags & 0x20) != 0)
        body->state = hero_pair_settle;
}
