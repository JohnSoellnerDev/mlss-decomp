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
    u8 fillerEE[0x114 - 0xEE];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    u8 filler0C[0x24 - 0x0C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    u8 filler30[0x38 - 0x30];
    s32 targetX;
    s32 targetY;
    u8 filler40[0x4C - 0x40];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0xAC - 0x88];
    s16 step;
    u16 timer;
    u8 fillerB0[0xC3 - 0xB0];
    s8 ofsX;
    s8 ofsY;
    u8 fillerC5[0xCA - 0xC5];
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
    u8 filler0B[0x70 - 0x0B];
    struct Hero *heroA;
    struct Hero *heroB;
};

extern struct World *gWorld;
extern u8 gSys[];

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void hero_b_step_once(struct HeroBody *body);
void hero_b_link_to_partner(struct HeroBody *body);

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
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

static inline void world_mode_set_bit5(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->modeByte;
    bits->f45 = bits->f45 | 2;
}

static inline u32 world_mode_bit2(void)
{
    return (((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & ~2) != 0;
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

/* Progress at least lo and step length within hi (clamped, lo at most hi). */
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

/* Hero B's step while it waits for the player: its progress advances, and inside the step window
   the keys set the top nibble of the body's timer (a pending command, low 12 bits kept). A pending
   command with a high enough value steps the hero (hero_b_step_once); otherwise, once the step
   ends, the hero links to its partner (hero_b_link_to_partner). */
void hero_b_step_with_input(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    s32 stepEnd;
    s32 stepStart;
    void (*fn)(struct HeroBody *);

    hero = gWorld->heroB;
    heroBody = &hero->body;
    stepEnd = 0x4000;
    stepStart = 0;
    state_stack_advance_progress(heroBody);
    if (hero->body.progress < stepEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.timer >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, stepStart, stepEnd) && (((struct SysKeys3E *)gSys)->keys & 2))
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x2000;
    if ((heroBody->timer >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, stepEnd))
    {
        world_mode_set_bit5();
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > stepEnd)
        goto after_zero;
    if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;
    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;
    heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
after_zero:
    {
        s32 tmode = heroBody->timer >> 12;
        if (tmode != 0 && step_in_window(heroBody, stepStart, stepEnd) && tmode > 1)
        {
            heroBody->timer &= 0xFFF;
            fn = hero_b_step_once;
            body->state = fn;
            fn(body);
            return;
        }
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        sprite_set_action(heroBody, 3, 0x2053, 0);
        ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        heroBody->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        heroBody->progress = 0;
        ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
    }
    body->state = hero_b_link_to_partner;
}
