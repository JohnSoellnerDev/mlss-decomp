#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    s16 scale;
    u8 filler08[0x11 - 0x08];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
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
    u8 fillerE4[0xEC - 0xE4];
    s16 poseIndex;
    u8 fillerEE[0xF6 - 0xEE];
    s16 unkF6;
    u8 fillerF8[0x111 - 0xF8];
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
    u32 unk94;
    u32 unk98;
    u32 unk9C;
    u8 fillerA0[0xA4 - 0xA0];
    s32 unkA4;
    u8 fillerA8[0xAC - 0xA8];
    s16 step;
    u16 timer;
    s16 jitterX;
    s16 jitterY;
    u8 fillerB4[0xC3 - 0xB4];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 fillerC6[0xCA - 0xC6];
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
    u8 filler7C[0x2BF - 0x7C];
    u8 unk2BF;
};

struct KeyState
{
    u8 filler0[0x3E];
    u16 held;
};

extern struct World *gWorld;
extern struct KeyState gSys;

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

/* Softer frame values (0x66) for the three body chains, layer 6 for every listed sprite. */
static inline void frames_soft(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->next;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->next;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->next;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 6;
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
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void step_motion(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 art, s32 x, s32 y, u32 extra);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void hero_pair_z_step_place_partner(struct HeroBody *body);
/* Hero B steps toward hero A: its progress advances and its scale follows its height. Inside the step
   window the A key sets the top nibble of its timer (a pending command, low 12 bits kept). A pending
   command of 2 counts a hit on hero A (unk9C) and sets hero A's pose and effects at two marks of that
   count; at the end of the step hero B takes hero A's height and passes to hero_pair_z_step_place_partner. */
void hero_b_step_window_a568(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 stepStart;
    s32 stepEnd;

    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    stepStart = 0;
    stepEnd = 0x4000;
    step_motion(body_b);

    if (body_b->posZ < body_b->targetZ && body_b->posZ / 0x100 < 0x10)
        body_a->sprite->scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body_b->posZ, 0x10);

    if (body_b->progress < stepEnd)
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;

    if ((body_b->timer >> 12) != 0)
        goto judged;

    if (step_reached(body_b, 0))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_soft(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, stepStart, stepEnd))
    {
        set_body_part(body_a, 1, 0x16, 0, 1);
        if ((gSys.held & 1) != 0)
            body_b->timer = (body_b->timer & 0xFFF) | 0x2000;
    }

    if ((body_b->timer >> 12) != 0)
        goto judged;

    if (step_reached(body_b, stepEnd))
    {
        world_mode_set_bit4();
        body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_a);
        goto judged;
    }

    if (body_b->progress > stepEnd)
        goto judged;

    if ((gSys.held & 1) == 0)
    {
        if ((gSys.held & 3) == 0)
            goto judged;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto judged;

    body_b->timer = (body_b->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts(body_a);

judged:
    {
        s32 timerMode = body_b->timer >> 12;
        s32 limit;
        s32 firstMark;
        s32 secondMark;

        if (timerMode != 0 && step_in_window(body_b, stepStart, stepEnd) && timerMode == 2)
        {
            body_a->unk9C++;
            body_b->timer &= 0xFFF;
            if ((gWorld->unk2BF & 0xC0) == 0)
            {
                limit = 3 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x3C, body_a->unk9C + 0x14);
                if (limit > 3)
                    limit = 3;
                firstMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(3, 3);
                secondMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(8, 3);
            }
            else if ((gWorld->unk2BF & 0xC0) == 0x40)
            {
                limit = 10 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(200, body_a->unk9C + 0x14);
                if (limit > 6)
                    limit = 6;
                firstMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(6, 3);
                secondMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xE, 3);
            }
            else
            {
                limit = 13 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x104, body_a->unk9C + 0x14);
                if (limit > 9)
                    limit = 9;
                firstMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(9, 3);
                secondMark = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x14, 3);
            }
            if (body_a->unkA4 < limit + 1)
            {
                body_a->unkA4++;
                body_set_pose(1, body_a, 0x16, -0x18);
                if (body_a->unkA4 == firstMark + 1)
                {
                    effect_spawn_at(0x2FF9, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
                    if (HERO_MODE_ACTIVE(body_a->mode))
                    {
                        sprite_set_action(body_a, 1, 0x2035, 0);
                        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
                    }
                }
                if (body_a->unkA4 == secondMark + 1)
                {
                    effect_spawn_at(0x2FF9, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100, body_a);
                    if (HERO_MODE_ACTIVE(body_a->mode))
                    {
                        sprite_set_action(body_a, 2, 0x2035, 0);
                        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
                    }
                }
            }
        }
    }

    if ((body_b->flags & 0x20) != 0)
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_a);
        body_b->posZ = body_a->posZ - ((0x100 - body_a->sprite->scale) << 4);
        sprite_set_action(body_b, body_a->sprite->unk21, 0x2064, body_a->sprite->unk23);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        body->state = hero_pair_z_step_place_partner;
    }
}
