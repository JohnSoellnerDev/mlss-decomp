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
    u8 filler0E4[0xEC - 0xE4];
    s16 poseIndex;
    u8 filler0EE[0x114 - 0xEE];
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
    u8 filler0B0[0xC3 - 0xB0];
    s8 ofsX;
    s8 ofsY;
    u8 filler0C5[0xCA - 0xC5];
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

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

extern struct World *gWorld;
extern u8 *gParty;
extern u8 gSys[];

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void step_motion(struct HeroBody *body);
void set_cur_flags_both(u32 value);

void hero_a_begin_slow_step(struct HeroBody *body);
void hero_a_link_to_partner(struct HeroBody *body);
void hero_a_step_once(struct HeroBody *body);
void hero_a_step_with_input(struct HeroBody *body);
void hero_a_show_anim_0(struct HeroBody *body);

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

/* Step of hero A's begin state: advances its body. Once the body's flag 0x20 is set, a walking
 * or jumping mode (2 or 4) starts a progress over 8 frames (0x4000 / 8 per frame), the hero's
 * active bit is cleared, and the body moves on to hero_a_show_anim_0. */
void hero_a_begin_step(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroA;

    step_motion(&hero->body);
    if ((hero->body.flags & 0x20) != 0)
    {
        if ((hero->body.mode & 6) == 2 || (hero->body.mode & 6) == 4)
        {
            hero->body.rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = hero_a_show_anim_0;
    }
}

void hero_a_begin_step_sprite(struct HeroBody *body)
{
    /* Once the sprite's animation is over (flag 8), starts the slow step. If the hero
       is active on the field, first sets its rate to 0x4000 / 4, resets its progress,
       and clears the active flag. */
    struct Hero *hero = gWorld->heroA;

    if ((hero->body.sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            hero->body.rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 4);
            hero->body.progress = 0;
            ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
        }
        body->state = hero_a_begin_slow_step;
    }
}

/* State of hero A's sequence: advances the progress of hero A's body; once it is done, sets
 * flag 0x40000000 on both heroes, plays sound 0x7C and, while the body is active, starts sprite
 * action 0x2024 and a new progress over 20 frames (0x4000 / 20 per frame). Clears the top 4 bits
 * of its timer and moves on to hero_a_step_with_input. */
void hero_a_begin_slow_step(struct HeroBody *body)
{
    struct Hero *hero = gWorld->heroA;
    struct HeroBody *body_a = &hero->body;

    state_stack_advance_progress(body_a);
    if ((hero->body.flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_cur_flags_both(0x40000000);
        set_slot_value(0x7C, -1); /* plays sound 0x7C */
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action(body_a, 1, 0x2024, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body_a->timer = body_a->timer & 0xFFF;
        body->state = hero_a_step_with_input;
    }
}

// Hero A's step while the player walks it along its route. Each frame the progress is advanced
// and the timer's top nibble is set to a pending action: a press of the button inside the step
// window starts a turn, reaching the end of the step sets the step-done bit, and holding the
// button down starts the next step. A pending action other than the first one switches the
// body to hero_a_step_once; otherwise the sprite is set up and the body hands over to the partner.
void hero_a_step_with_input(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *hero_body;
    s32 step_end;
    s32 step_start;
    s32 timer_mode;
    void (*fn)(struct HeroBody *);

    hero = gWorld->heroA;
    hero_body = &hero->body;
    step_end = 0x4000;
    step_start = 0;
    state_stack_advance_progress(hero_body);
    if (hero->body.progress < step_end)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.timer >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, step_start, step_end) && (((struct SysKeys3E *)gSys)->keys & 1))
        hero_body->timer = (hero_body->timer & 0xFFF) | 0x2000;
    if ((hero_body->timer >> 12) != 0)
        goto after_zero;
    if (step_reached(hero_body, step_end))
    {
        world_mode_set_bit4();
        hero_body->timer = (hero_body->timer & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (hero_body->progress > step_end)
        goto after_zero;
    if (!((((struct SysKeys3E *)gSys)->keys & 1) || (((struct SysKeys3E *)gSys)->keys & 3)))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    hero_body->timer = (hero_body->timer & 0xFFF) | 0x1000;
after_zero:
    timer_mode = hero_body->timer >> 12;
    if (timer_mode != 0 && step_in_window(hero_body, step_start, step_end) && timer_mode > 1)
    {
        hero_body->timer &= 0xFFF;
        fn = hero_a_step_once;
        body->state = fn;
        fn(body);
        return;
    }
    if ((hero_body->flags & 0x20) == 0)
        return;
    if ((hero_body->mode & 6) == 2 || (hero_body->mode & 6) == 4)
    {
        sprite_set_action(hero_body, 3, 0x2024, 0);
        ((struct HeroSpriteBits *)&hero_body->sprite->flags)->mode = 1;
    }
    if ((hero_body->mode & 6) == 2 || (hero_body->mode & 6) == 4)
    {
        hero_body->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        hero_body->progress = 0;
        ((struct HeroFlagBits *)&hero_body->flags)->active = 0;
    }
    body->state = hero_a_link_to_partner;
}
