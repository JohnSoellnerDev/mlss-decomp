#include "global.h"
#include "ram_routines.h"

#define KEY_A 1
#define KEY_B 2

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
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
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
    u8 filler88[0x92 - 0x88];
    u16 height;
    u8 filler94[0x9C - 0x94];
    u32 unk9C;
    u8 fillerA0[0xAC - 0xA0];
    s16 step;
    u16 timer;
    u8 fillerB0[0xC3 - 0xB0];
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
    u8 mode;
    u8 filler0B[0x0E - 0x0B];
    u8 unkE;
    u8 filler0F[0x70 - 0x0F];
    struct Hero *heroA;
    struct Hero *heroB;
};

extern struct World *gWorld;

void state_stack_advance_progress(struct HeroBody *body);
void hero_b_drop_node_702c(struct HeroBody *body);
void hero_b_drop_node_6c40(struct HeroBody *body);
void hero_b_node_input_step_b_6a3c(struct HeroBody *body);
void set_slot_value(u32 id, s32 value);
void sprite_entry_update(struct HeroNode *node);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);

extern u8 gSys[];

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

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

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

static inline void world_mode_bits_set_2(void)
{
    struct WorldModeBits *bits = (struct WorldModeBits *)&gWorld->mode;
    bits->f45 = bits->f45 | 2;
}

/*
 * Hero B holds a node: moves the node with the sprite, takes the B press (or A/B) that drops it on the
 * partner, and, once the link flag (0x20) is set, releases the node and hands over to
 * hero_b_node_input_step_b_6a3c.
 */
void hero_b_node_input_step_67a8(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroNode *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    void (*nextState)(struct HeroBody *);

    hero = gWorld->heroB;
    heroBody = &hero->body;
    progressEnd = 0x4000;
    progressStart = 0;
    state_stack_advance_progress(heroBody);
    node = heroBody->node;
    sprite_entry_update(node);
    node->x = heroBody->sprite->unk0 + 0x14;
    node->y = heroBody->sprite->unk2 - 0xE;
    node->z = heroBody->sprite->unkE - 1;
    if (hero->body.progress < progressEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.timer >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, progressStart, progressEnd) && (((struct SysKeys3E *)gSys)->keys & KEY_B))
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x2000;
    if ((heroBody->timer >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, progressEnd))
    {
        world_mode_bits_set_2();
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > progressEnd)
        goto after_zero;
    if (!(((struct SysKeys3E *)gSys)->keys & (KEY_A | KEY_B)))
        goto after_zero;
    world_mode_bits_set_2();
    if ((((u32)gWorld->mode << 28) >> 30 & ~2) != 0)
        goto after_zero;
    heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
after_zero:
    timerMode = heroBody->timer >> 12;
    if (timerMode != 0 && step_in_window(heroBody, progressStart, progressEnd) && timerMode > 1)
    {
        heroBody->timer &= 0xFFF;
        nextState = hero_b_drop_node_6c40;
        body->state = nextState;
        nextState(body);
        return;
    }
    if ((heroBody->flags & 0x20) == 0)
        return;
    set_slot_value(0x156, -1);
    {
        struct HeroNode *rec = heroBody->node;

        obj_load_record(rec, 1, -1, 0, 0);
        ((struct HeroSpriteBits *)&((struct HeroSprite *)rec)->flags)->mode = 0;
    }
    if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
    {
        heroBody->rate = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x4000, 0x78);
        heroBody->progress = 0;
        ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
    }
    heroBody->timer &= 0xFFF;
    body->state = hero_b_node_input_step_b_6a3c;
}

/*
 * Hero B's per-frame input step. Moves the hero's body along its progress and places its node at the sprite.
 * Pressing the 2 key during the first window starts the timer's first mode (0x2000); reaching the end of the
 * progress, or a pressed key 1 or 3 while the world is in mode 0, sets the timer's second mode (0x1000).
 * A timer mode above 1 inside the window ends the step by dropping the node, and a flagged body is dropped
 * by the other handler.
 */
void hero_b_node_input_step_b_6a3c(struct HeroBody *body)
{
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroNode *node;
    s32 progressEnd;
    s32 progressStart;
    s32 timerMode;
    void (*fn)(struct HeroBody *);

    hero = gWorld->heroB;
    heroBody = &hero->body;
    progressEnd = 0x4000;
    progressStart = 0;
    state_stack_advance_progress(heroBody);
    node = heroBody->node;
    sprite_entry_update(node);
    node->x = heroBody->sprite->unk0 + 0x14;
    node->y = heroBody->sprite->unk2 - 0xE;
    node->z = heroBody->sprite->unkE - 1;
    if (hero->body.progress < progressEnd)
        ((struct HeroFlagBits *)&hero->body.flags)->active = 0;
    if ((hero->body.timer >> 12) != 0)
        goto after_zero;
    if (step_in_window(&hero->body, progressStart, progressEnd) && (((struct SysKeys3E *)gSys)->keys & 2))
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x2000;
    if ((heroBody->timer >> 12) != 0)
        goto after_zero;
    if (step_reached(heroBody, progressEnd))
    {
        world_mode_bits_set_2();
        heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
        goto after_zero;
    }
    if (heroBody->progress > progressEnd)
        goto after_zero;
    if (!(((struct SysKeys3E *)gSys)->keys & 3))
        goto after_zero;
    world_mode_bits_set_2();
    if ((((u32)gWorld->mode << 28) >> 30 & ~2) != 0)
        goto after_zero;
    heroBody->timer = (heroBody->timer & 0xFFF) | 0x1000;
after_zero:
    timerMode = heroBody->timer >> 12;
    if (timerMode != 0 && step_in_window(heroBody, progressStart, progressEnd) && timerMode > 1)
    {
        heroBody->timer &= 0xFFF;
        fn = hero_b_drop_node_702c;
        body->state = fn;
        fn(body);
        return;
    }
    if (heroBody->flags & 0x20)
        body->state = hero_b_drop_node_6c40;
}
