#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x06];
    u16 unk06;
    u8 filler08[0x11 - 0x08];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 layer;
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
    u8 filler0EE[0xF6 - 0xEE];
    s16 displayTimer;
    u8 filler0F8[0x111 - 0xF8];
    u8 flags111;
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    struct HeroBody *next;
    u8 filler04[0x08 - 0x04];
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
    struct HeroBody *child;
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
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    s16 height;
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
    u8 filler0B[0x0C - 0x0B];
    u8 view;
    u8 filler0D[0x58 - 0x0D];
    struct Hero *list[6];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *layers;
};

struct SysKeys3E
{
    u8 filler0[0x3E];
    u16 keys;
};

extern struct World *gWorld;
extern u8 gSys[];

void set_slot_value(u32 id, s32 value);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void hero_a_step_window_2fec(struct HeroBody *body);
void set_motion_offsets(struct HeroBody *body, u32 value);
void state_stack_advance_progress(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_body_part(struct HeroBody *body, u32 kind, s32 x, s32 y, s32 arg5);
void body_set_pose(u32 kind, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void find_frame_entry(struct HeroBody *body, u32 index);
void hero_a_place_on_partner_offset(struct HeroBody *body);
void hero_a_step_sprite_anim5_to_3754(struct HeroBody *body);

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit set when the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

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

/* Once hero B's animation has finished: sound 0xAF, an active hero B plays action 0xB (0x2063), and
   an active hero A gets a fresh step of 10 frames (rate 0x4000 / 10, progress 0). Hero A's step marks
   (timer bits 12-15) are cleared and hero_a_step_window_2fec runs the step. */
void hero_b_visible_anim_b_rate_a(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->heroA->body;
    struct HeroBody *heroB = &gWorld->heroB->body;

    if ((heroB->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(heroB->mode))
        {
            sprite_set_action(heroB, 0xB, 0x2063, 0);
            ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            heroA->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xA);
            heroA->progress = 0;
            ((struct HeroFlagBits *)&heroA->flags)->active = 0;
        }
        heroA->timer = heroA->timer & 0xFFF;
        body->state = hero_a_step_window_2fec;
    }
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
            p->sprite->layer = 3;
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
            p->sprite->layer = 0x10;
        p = p->next;
    }
}

/* Hero A steps through the window: frame and layer values at the marks around the end of the
   step, a body part and pose for hero B on the B key, then the partner target, height and the
   next state. */
void hero_a_step_window_2fec(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 stepEnd;
    s32 stepMid;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    s32 height;
    u32 modeBits;
    void (*fn)(struct HeroBody *);

    heroA = &gWorld->heroA->body;
    heroB = &gWorld->heroB->body;
    partner = body->partner;
    stepEnd = 0x4000;
    stepMid = 0x4000;
    state_stack_advance_progress(heroA);
    rate = heroA->rate;
    leadStep = stepEnd - (((rate << 2) + rate) << 1);
    stepLo = stepEnd - (rate << 3);
    stepEnd += rate << 1;

    if (heroA->progress < stepEnd)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((heroA->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, leadStep))
    {
        if ((gWorld->view & 8) != 0)
            frames_win(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, stepLo, stepEnd))
    {
        set_body_part(heroB, 2, 0x14, 0, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 2) != 0)
        {
            body_set_pose(1, heroB, 0, -0x28);
            obj_free_parts(heroB);
            world_mode_set_bit5();
            if (!world_mode_bit2())
            {
                if ((gWorld->view & 8) != 0)
                    frames_full(heroA, heroB, partner);
                else
                    frames_full(heroA, heroB, partner);
                display_flush();
            }
            heroA->timer = (heroA->timer & 0xFFF) | 0x2000;
        }
    }

    if ((heroA->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, stepEnd))
    {
        world_mode_set_bit5();
        heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
        if ((gWorld->view & 8) != 0)
            frames_full(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        display_flush();
        obj_free_parts(heroB);
        goto after_zero;
    }

    if (heroA->progress > stepEnd)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
        goto after_zero;

    world_mode_set_bit5();
    if (world_mode_bit2())
        goto after_zero;

    heroA->timer = (heroA->timer & 0xFFF) | 0x1000;
    if ((gWorld->view & 8) != 0)
        frames_full(heroA, heroB, partner);
    else
        frames_full(heroA, heroB, partner);
    display_flush();
    obj_free_parts(heroB);
    body_set_pose(6, heroB, 0, -0x28);

after_zero:
    {
        s32 timerMode = heroA->timer >> 12;
        if (timerMode != 0 && step_in_window(heroA, stepMid, stepEnd) && timerMode > 1)
        {
            heroA->timer &= 0xFFF;
            fn = hero_a_place_on_partner_offset;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    set_slot_value(0x7D, -1);
    modeBits = heroA->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        targetX = partner->targetX / 0x100 + partner->ofsX - 10;
        targetY = partner->targetY / 0x100 + partner->ofsY + 3;
        targetZ = partner->targetZ / 0x100 + partner->ofsZ - 0x15;
        place_targets(heroA, targetX, targetY, targetZ, -1);
        if ((u8 *)partner == (u8 *)partner->data + 8)
        {
            height = partner->ofsZ;
        }
        else
        {
            find_frame_entry(partner, 0);
            height = partner->unk47;
        }
        height += partner->targetZ / 0x100;
        height += MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x19, height * height / 0x40 - 5);
        heroA->height = height;
        set_motion_offsets(heroA, 0x600);
    }
    modeBits = heroA->mode & 6;
    if (modeBits == 2 || modeBits == 4)
    {
        sprite_set_action(heroA, 4, 0x2034, 0);
        ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
    }
    heroA->timer &= 0xFFF;
    body->state = hero_a_step_sprite_anim5_to_3754;
}
