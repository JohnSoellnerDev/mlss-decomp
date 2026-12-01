#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0x0E - 0x04];
    u16 unkE;
    u8 filler10[0x11 - 0x10];
    u8 mirrorFlags;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

struct HeroNode
{
    u16 x;
    u16 y;
    u8 filler4[0x0E - 0x04];
    u16 z;
};

struct KeyState
{
    u8 filler0[0x3C];
    u16 held;
    u16 pressed;
};

extern struct KeyState gSys;

#define KEY_A 1
#define KEY_B 2

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroFlagBits
{
    u8 unk0 : 5;
    u8 active : 1;
    u8 unk6 : 2;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 fillerE4[0xEC - 0xE4];
    s16 pose;
    u8 fillerEE[0x114 - 0xEE];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags;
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
    u8 filler30[0x34 - 0x30];
    struct HeroNode *node;
    s32 targetX;
    s32 targetY;
    u8 filler40[0x4C - 0x40];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    const u8 *anim;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA;
    s16 spanB;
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
    u8 mode;
    u8 filler0B[0x70 - 0x0B];
    struct Hero *heroA;
    struct Hero *heroB;
};

extern struct World *gWorld;

void state_stack_advance_progress(struct HeroBody *body);
void hero_a_drop_node_5f18(struct HeroBody *body);
void hero_a_release_node(struct HeroBody *body);
void sprite_entry_update(struct HeroNode *node);
void set_slot_value(u32 id, s32 value);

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
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->mode;
    bits->f45 = bits->f45 | 1;
}

static inline u32 world_mode_bit3(void)
{
    return (((struct WorldMode2Bits *)&gWorld->mode)->g23 & ~1) != 0;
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

void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void hero_a_node_step_with_input_b(struct HeroBody *body);
/* Hero A holds a node: moves the node with the sprite, takes the A/B press that drops it on the
   partner, and, once the link flag (0x20) is set, releases the node and hands over to
   hero_a_node_step_with_input_b. */
void hero_a_node_step_with_input(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *body_a;
    struct HeroNode *node;
    s32 progress_end;
    s32 progress_start;
    s32 timer_action;
    void (*next_state)(struct HeroBody *);

    hero = gWorld->heroA;
    body_a = &hero->body;
    progress_end = 0x4000;
    progress_start = 0;
    state_stack_advance_progress(body_a);
    node = body_a->node;
    sprite_entry_update(node);
    node->x = body_a->sprite->unk0 + 0x14;
    node->y = body_a->sprite->unk2 - 0xE;
    node->z = body_a->sprite->unkE - 1;
    if (hero->body.progress < progress_end)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.timer >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, progress_start, progress_end) && (gSys.pressed & KEY_A))
        body_a->timer = (body_a->timer & 0xFFF) | 0x2000;
    if ((body_a->timer >> 12) != 0)
        goto after_zero;
    if (step_reached(body_a, progress_end))
    {
        world_mode_set_bit4();
        body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (body_a->progress > progress_end)
        goto after_zero;
    if (!((gSys.pressed & KEY_A) || (gSys.pressed & (KEY_A | KEY_B))))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    body_a->timer = (body_a->timer & 0xFFF) | 0x1000;
after_zero:
    timer_action = body_a->timer >> 12;
    if (timer_action != 0 && step_in_window(body_a, progress_start, progress_end) && timer_action > 1)
    {
        body_a->timer &= 0xFFF;
        next_state = hero_a_release_node;
        body->state = next_state;
        next_state(body);
        return;
    }
    if ((body_a->flags & 0x20) == 0)
        return;
    set_slot_value(0x158, -1);
    {
        struct HeroSprite *spr = (struct HeroSprite *)body_a->node;
        obj_load_record(spr, 1, -1, 0, 0);
        ((struct HeroSpriteBits *)&spr->flags)->mode = 0;
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x78);
        body_a->progress = 0;
        ((struct HeroFlagBits *)&body_a->flags)->active = 0;
    }
    body_a->timer &= 0xFFF;
    body->state = hero_a_node_step_with_input_b;
}

/* Per-frame step of hero A's node: keeps the node on the sprite, sets the timer's drop request
 * (0x1000 once the step is reached, 0x2000 on a button press inside the window), then drops the
 * node (hero_a_drop_node_5f18) on a press in the window, or releases it (hero_a_release_node) when
 * flags 0x20 is set. */
void hero_a_node_step_with_input_b(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroNode *node;
    s32 windowEnd;
    s32 windowStart;
    s32 timerMode;
    void (*fn)(struct HeroBody *);

    hero = gWorld->heroA;
    heroBody = &hero->body;
    windowEnd = 0x4000;
    windowStart = 0;
    state_stack_advance_progress(heroBody);
    node = heroBody->node;
    sprite_entry_update(node);
    node->x = heroBody->sprite->unk0 + 0x14;
    node->y = heroBody->sprite->unk2 - 0xE;
    node->z = heroBody->sprite->unkE - 1;
    if (hero->body.progress < windowEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.timer >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, windowStart, windowEnd) && (gSys.pressed & 1))
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x2000;
    if ((heroBody->timer >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, windowEnd))
    {
        world_mode_set_bit4();
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > windowEnd)
        goto after_zero;
    if (!((gSys.pressed & 1) || (gSys.pressed & 3)))
        goto after_zero;
    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;
    heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
after_zero:
    timerMode = heroBody->timer >> 12;
    if (timerMode != 0 && step_in_window(heroBody, windowStart, windowEnd) && timerMode > 1)
    {
        heroBody->timer &= 0xFFF;
        fn = hero_a_drop_node_5f18;
        body->state = fn;
        fn(body);
        return;
    }
    if (heroBody->flags & 0x20)
        body->state = hero_a_release_node;
}
