#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    s16 scale;
    u8 filler8[0x11 - 0x08];
    u8 mirror;
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F[0x20 - 0x1F];
    u8 frame;
    u8 unk21;
    u8 filler22;
    u8 unk23;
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
    u8 filler0EE[0x114 - 0xEE];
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
    u8 filler44[0x47 - 0x44];
    s8 unk47;
    u8 filler48[0x4C - 0x48];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    s16 rate;
    s16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    u8 filler94[0xAC - 0x94];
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

struct World
{
    u8 filler0[0x0A];
    u8 modeByte;
    u8 filler0B;
    u8 flagsC;
    u8 filler0D[0x70 - 0x0D];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *nodes;
};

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

struct WorldFlagsCBits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
};

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)
/* HeroBody.flags: set by state_stack_advance_progress once progress passes 0x3FFF */
#define HERO_MOTION_DONE 0x20

struct KeyState
{
    u8 filler0[0x3E];
    u16 held;
};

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
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->next;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 8;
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
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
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
    rate = body_a->rate;
    lead_step_7 = lead_step_5 + rate * -7;
    lead_step_5 += rate * -5;
    end = full_progress + rate * 7;

    if (body_a->progress < end)
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;

    if ((body_a->timer >> 12) != 0)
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
        if ((gSys.held & 1) != 0)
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
            body_a->timer = (body_a->timer & 0xFFF) | 0x2000;
        }
    }

    if ((body_a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(body_a, end))
    {
        world_mode_set_bit4();
        body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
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

    if ((gSys.held & 1) == 0)
    {
        if ((gSys.held & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_a);
    body_set_pose(6, body_a, -0x2A, 0x14);

after_zero:
    {
        s32 timer_mode = body_a->timer >> 12;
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
            body_a->timer &= 0xFFF;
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
