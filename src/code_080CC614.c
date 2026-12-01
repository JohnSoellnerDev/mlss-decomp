#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x0E];
    u16 unkE;
    u8 filler10[0x11 - 0x10];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

struct HeroMirrorBits
{
    u8 unk0 : 6;
    u8 flip : 1;
    u8 unk7 : 1;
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

struct HeroChildFlagBits
{
    u8 bit0 : 1;
    u8 unk1 : 1;
    u8 bit2 : 1;
    u8 unk3 : 5;
};

struct HeroCcBits
{
    u8 low : 7;
    u8 high : 1;
};

struct HeroEffectDesc
{
    u8 filler0[0x1C];
    u8 unk1C;
};

struct HeroDataFlagBits
{
    u8 unk0 : 1;
    u8 partnerLinked : 1;
    u8 unk2 : 6;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler0E4[0xEC - 0xE4];
    s16 poseIndex;
    u8 filler0EE[0xF0 - 0xEE];
    struct HeroEffectDesc *effect;
    u8 filler0F4[0xF6 - 0xF4];
    s16 displayTimer; /* hp (see code_080AD9C4) */
    u8 filler0F8[0x111 - 0xF8];
    u8 flags111;      /* bit 1: damage that would defeat it doesn't */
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
    struct HeroBody *child;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    u8 filler40[0x4C - 0x40];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x75 - 0x70];
    u8 unk75;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    s16 spanA;
    s16 spanB;
    u32 spanY;
    u8 filler8C[0x92 - 0x8C];
    u16 height;
    u8 filler94[0x9C - 0x94];
    u32 unk9C;
    s32 unkA0;
    u32 unkA4;
    u8 filler0A8[0xAC - 0xA8];
    s16 step;
    u16 timer;
    u8 filler0B0[0xC3 - 0xB0];
    s8 ofsX;
    s8 ofsY;
    u8 filler0C5[0xCA - 0xC5];
    u16 scale;
    u8 cc;
};

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit 5: state_stack_advance_progress has finished the current motion. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroSprite.flags bit 3: the sprite's current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 0x08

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
    u8 filler0D;
    u8 unk0E;
    u8 filler0F[0x70 - 0x0F];
    struct Hero *heroA;
    struct Hero *heroB;
    struct HeroBody *nodes;
    u8 filler7C[0x24C - 0x7C];
    void *trackedObj;
    u8 filler250[0x2BF - 0x250];
    u8 unk2BF; /* bits 6-7: press-count tier */
};

struct HeroPoseFlagsB
{
    u8 low6 : 6;
    u8 high2 : 2;
};

/* Party flag bytes read as bits 0-5 and as bits 2-7 (see code_080D3644 PoseByte47/49) */
struct PartyFlagsLow6
{
    u8 low6 : 6;
    u8 hi2 : 2;
} __attribute__((packed));

struct PartyFlagsHigh6
{
    u32 low2 : 2;
    u32 high6 : 6;
} __attribute__((packed));

extern struct World *gWorld;
extern u8 *gParty;

void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void schedule_pose_task(struct HeroBody *obj);
void hero_b_step_rate_16_when_a_idle(struct HeroBody *body);
void hero_pair_finish_place_both(struct HeroBody *body);
void hero_a_sprite_active_place_finish(struct HeroBody *body);
void hero_pair_pose_b_mode(struct HeroBody *body);
void hero_a_spawn_child(struct HeroBody *body);
void hero_pair_anim_b_rate10(struct HeroBody *body);
void hero_a_child_anim_then_done(struct HeroBody *body);
void hero_a_press_pose_cdbd4(struct HeroBody *body);
void hero_pair_b_step_cc7a0(struct HeroBody *body);
void hero_pair_link_b_fx_rate20_alt(struct HeroBody *body);
void pair_scan_hero_pair_place_both_finish(struct HeroBody *body);
void pair_scan_hero_pair_place_both_finish_alt(struct HeroBody *body);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void hero_a_anim_reset_mirror(struct HeroBody *body);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
struct HeroBody *obj_spawn_linked(struct HeroBody *parent, u32 kind, u32 value);
void state_stack_advance_progress(struct HeroBody *body);
void set_body_part(struct HeroBody *body, u32 kind, s32 x, s32 y, s32 arg5);
void body_set_pose(u32 kind, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);

extern u8 gSys[];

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
    p = gWorld->nodes;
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
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->link;
    }
}

/* Dimmed frame values for the three body chains, layer 8 for every listed sprite. */
static inline void frames_dim(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x80;
        p = p->child;
    }
    p = gWorld->nodes;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 8;
        p = p->link;
    }
}

// Pair move, first step: sets the top two bits of the world's mode byte, puts hero A's byte 0x75
// (the draw depth) 8 below hero B's, and switches both drawn heroes to action 5 (anims 0x2035 for
// A, 0x2064 for B, looping); hero_pair_anim_b_rate10 follows.
void hero_pair_prepare_anim(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    u8 mode;

    mode = gWorld->modeByte;
    gWorld->modeByte = mode | 0xC0;
    body_a = &gWorld->heroA->body;
    body_b = &gWorld->heroB->body;
    body_a->unk75 = body_b->unk75 - 8;
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action(body_a, 5, 0x2035, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action(body_b, 5, 0x2064, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    body->state = hero_pair_anim_b_rate10;
}

// Pair move, second step: once hero B's animation from hero_pair_prepare_anim ends, plays sound
// 0x88, switches both drawn heroes to action 6 (anims 0x2035 for A, 0x2064 for B), starts a
// 10-frame motion for hero B and goes on to hero_pair_b_step_cc7a0.
void hero_pair_anim_b_rate10(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x88, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action(body_a, 6, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 6, 0x2064, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            // Motion over 10 frames: progress runs to 0x4000 in steps of rate.
            body_b->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 10);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body_b->timer = body_b->timer & 0xFFF;
        body->state = hero_pair_b_step_cc7a0;
    }
}

void hero_pair_anim7_b_rate8(struct HeroBody *body);
void hero_pair_link_b_fx_rate20(struct HeroBody *body);
/* Hero pair B step: the B hero's window runs from the step start to the full step; the A
   key inside it moves the A hero into its pose and sets the timer, a reached step or a
   key ends it, and a timer mode above 1 hands over to the rate-8 animation. */
void hero_pair_b_step_cc7a0(struct HeroBody *body)
{
    struct HeroBody *a_body;
    struct Hero *hero_b;
    struct HeroBody *b_body;
    struct HeroBody *partner;
    s32 step_start;
    s32 step_full;
    void (*fn)(struct HeroBody *);

    a_body = &gWorld->heroA->body;
    hero_b = gWorld->heroB;
    b_body = &hero_b->body;
    partner = body->partner;
    step_start = 0;
    step_full = 0x4000;
    state_stack_advance_progress(b_body);

    if (b_body->progress < step_full)
        ((struct HeroFlagBits *)&b_body->flags)->active = 0;

    if ((b_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, step_start))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(b_body, step_start, step_full))
    {
        set_body_part(a_body, 1, -0x1C, -0xC, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(2, a_body, -0x28, -0x18);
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
            b_body->timer = (b_body->timer & 0xFFF) | 0x2000;
        }
    }

    if ((b_body->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(b_body, step_full))
    {
        world_mode_set_bit4();
        b_body->timer = (b_body->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a_body, b_body, partner);
        else
            frames_full(a_body, b_body, partner);
        display_flush();
        obj_free_parts(a_body);
        goto after_zero;
    }

    if (b_body->progress > step_full)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    b_body->timer = (b_body->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(a_body, b_body, partner);
    else
        frames_full(a_body, b_body, partner);
    display_flush();
    obj_free_parts(a_body);
    body_set_pose(6, a_body, -0x28, -0x18);

after_zero:
    {
        /* a timer mode above 1 inside the window starts the rate-8 animation */
        s32 timer_mode = b_body->timer >> 12;
        if (timer_mode != 0 && step_in_window(b_body, step_start, step_full) && timer_mode > 1)
        {
            b_body->timer &= 0xFFF;
            fn = hero_pair_anim7_b_rate8;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if ((b_body->flags & 0x20) != 0)
    {
        set_slot_value(0x32, -1);
        if (HERO_MODE_ACTIVE(a_body->mode))
        {
            sprite_set_action(a_body, 8, 0x2035, 0);
            ((struct HeroSpriteBits *)&a_body->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            sprite_set_action(b_body, 8, 0x2064, 0);
            ((struct HeroSpriteBits *)&b_body->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(b_body->mode))
        {
            b_body->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            b_body->progress = 0;
            ((struct HeroFlagBits *)&b_body->flags)->active = 0;
        }
        body->state = hero_pair_link_b_fx_rate20;
    }
}

/* Hero B's hit on its target (body->partner): once B's motion is done, sound 0x63, the target's link
   bit is cleared and attack 0x040322AB applied. A target that survives gets effect 0x71F at height
   0x10. B then takes a 20-frame step and the pair goes on to pair_scan_hero_pair_place_both_finish. */
void hero_pair_link_b_fx_rate20(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->partner;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x63, -1);
        ((struct HeroDataFlagBits *)&target->data->flags111)->partnerLinked = 0;
        ((struct HeroCcBits *)&body_b->cc)->low = 0;
        body_b->scale = 0x100;
        resolve_contact_action(body_b, target, 0, 0, 0x040322AB);
        body_b->count = body_b->count + 1;
        if (target->data->displayTimer > 0 || (target->data->flags111 & 2) != 0)
        {
            s32 x = (target->targetX / 256) + target->ofsX;
            s32 y = (target->targetY / 256) + target->ofsY;
            effect_spawn_at(0x71F, x, y, 0x10, target);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = pair_scan_hero_pair_place_both_finish;
    }
}

// Advances hero B's motion; once it has finished, puts hero B and then hero A back on
// their home positions in their idle pose (facing by their span) and lets each finish its turn.
void pair_scan_hero_pair_place_both_finish(struct HeroBody *self)
{
    struct HeroBody *bodyA;
    struct Hero *heroB;
    struct HeroBody *bodyB;
    struct HeroData *data;
    s32 t;
    s32 homeX;
    s32 homeY;
    s32 homeH;
    s16 *span;

    bodyA = &gWorld->heroA->body;
    heroB = gWorld->heroB;
    bodyB = &heroB->body;
    state_stack_advance_progress(bodyB);
    /* flags bit 5: the motion has finished */
    if (heroB->body.flags & 0x20)
    {
        set_slot_value(0x53, -1);

        /* Hero B: back home (pixels, rounded towards zero), idle pose, done. */
        if ((heroB->body.mode & 6) == 2 || (heroB->body.mode & 6) == 4)
        {
            data = bodyB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyB, homeX, homeY, homeH, -1);
            set_motion_start(bodyB, 0x400);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action(bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyB, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = &bodyB->spanA)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }

        /* Hero A: the same. */
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyA, homeX, homeY, homeH, -1);
            set_motion_start(bodyA, 0x400);
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action(bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyA, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = &bodyA->spanA)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
}

// Pair move, wind-up for hero B's strong hit: switches both drawn heroes to action 7 (anims
// 0x2035 for A, 0x2064 for B) in sprite mode 1, starts an 8-frame motion for hero B and goes
// on to hero_pair_link_b_fx_rate20_alt.
void hero_pair_anim7_b_rate8(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;

    if (HERO_MODE_ACTIVE(hero_a->body.mode))
    {
        sprite_set_action(body_a, 7, 0x2035, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action(body_b, 7, 0x2064, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        // Motion over 8 frames: progress runs to 0x4000 in steps of rate.
        body_b->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }
    body->state = hero_pair_link_b_fx_rate20_alt;
}

/* Hero B's strong hit on its target (body->partner): once B's motion is done, sound 0x55, the
   target's link bit is cleared and attack 0x050323AB applied. A target that survives gets effect
   0x2F6F (0x2E93 when its effect descriptor's upper nibble at 0x1C is 0). B then takes a 20-frame
   step and the pair goes on to pair_scan_hero_pair_place_both_finish_alt. */
void hero_pair_link_b_fx_rate20_alt(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->partner;
    u32 effectId;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0x55, -1);
        ((struct HeroDataFlagBits *)&target->data->flags111)->partnerLinked = 0;
        ((struct HeroCcBits *)&body_b->cc)->low = 0x50;
        body_b->scale = 0x100;
        resolve_contact_action(body_b, target, 0, 0, 0x050323AB);
        body_b->count = body_b->count + 1;
        if (target->data->displayTimer > 0 || (target->data->flags111 & 2) != 0)
        {
            s32 x = (target->targetX / 256) + target->ofsX;
            s32 y = (target->targetY / 256) + target->ofsY;
            u32 kind = target->data->effect->unk1C >> 4;
            effectId = 0x2F6F;
            if (kind == 0)
            {
                effectId -= 0xDC;
            }
            effect_spawn_at(effectId, x, y, 0, target);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 20);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = pair_scan_hero_pair_place_both_finish_alt;
    }
}

/*
 * Moves hero B on; once its motion is done (sound 0x53), sends hero B and then hero A back
 * to their home positions (data->target, in pixels) at speed 0x400, each in its standing pose
 * (0x2002, or 0x204F when it has a pose index) facing the way its span says, and leaves both
 * waiting in enter_finish_rebuild for the walk to end.
 */
void pair_scan_hero_pair_place_both_finish_alt(struct HeroBody *body)
{
    struct HeroBody *bodyA;
    struct Hero *heroB;
    struct HeroBody *bodyB;
    struct HeroData *data;
    s32 t;
    s32 homeX;
    s32 homeY;
    s32 homeH;
    s16 *span;

    bodyA = &gWorld->heroA->body;
    heroB = gWorld->heroB;
    bodyB = &heroB->body;
    state_stack_advance_progress(bodyB);
    if (heroB->body.flags & HERO_FLAG_MOTION_DONE)
    {
        set_slot_value(0x53, -1);

        /* hero B */
        if (HERO_MODE_ACTIVE(heroB->body.mode))
        {
            data = bodyB->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyB, homeX, homeY, homeH, -1);
            set_motion_start(bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action(bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyB, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = &bodyB->spanA)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild(bodyB);
        }

        /* hero A */
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            data = bodyA->data;
            t = data->targetX;
            if (t < 0)
                t += 0xff;
            homeX = t >> 8;
            t = data->targetY;
            if (t < 0)
                t += 0xff;
            homeY = t >> 8;
            t = data->targetH;
            if (t < 0)
                t += 0xff;
            homeH = t >> 8;
            place_targets(bodyA, homeX, homeY, homeH, -1);
            set_motion_start(bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action(bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action(bodyA, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = &bodyA->spanA)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild(bodyA);
        }
    }
}

/* Waits for hero A's body to finish its motion. Once hero A's flag 0x20 is set, it releases the slot-0x2E
   value, sets hero A to the wait-for-place animation (0xA, 0x2035) unless it is in a locked mode, and hands
   the body over to hero_a_sprite_active_place_finish. */
void hero_pair_anim_a_wait(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;

    step_motion(body_a);
    if ((hero_a->body.flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((hero_a->body.mode & 6) == 2 || (hero_a->body.mode & 6) == 4)
        {
            sprite_set_action(body_a, 0xA, 0x2035, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        body->state = hero_a_sprite_active_place_finish;
    }
}

/* Pair pose A: when hero A's sprite has finished its animation, starts the drawn pose (action 8,
 * anim 0x2034) if hero A is in an active mode, then moves the pair on to hero_pair_finish_place_both. */
void hero_pair_pose_a_anim(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;

    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action(body_a, 8, 0x2034, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_pair_finish_place_both;
    }
}

/* Steps hero B's motion. Once hero B's flag 0x20 is set (its motion has finished), hands body on to
 * hero_b_step_rate_16_when_a_idle. */
void hero_b_wait_idle(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;

    step_motion(&hero_b->body);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        body->state = hero_b_step_rate_16_when_a_idle;
    }
}

/* Starts the pose for both heroes of the pair: reads the pose value from the party record, gives the
   partner and both heroes the same animation, partner and frame, and resets their counters. Then it
   hands over to hero_pair_pose_b_mode and schedules the partner's pose task. Returns 1. */
u32 hero_pair_init_pose_partner(struct HeroBody *body)
{
    struct HeroData *data;
    u8 *poseRecord;
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    void *anim;

    poseRecord = gParty - ((((body->data->poseIndex << 4) - body->data->poseIndex) << 2) + 0x3C);
    data = body->data;
    data->poseValue = *(u16 *)(poseRecord + 0x2A);
    heroA = &gWorld->heroA->body;
    heroB = &gWorld->heroB->body;
    partner = body->partner;
    heroB->partner = partner;
    heroA->partner = partner;
    anim = body->anim;
    heroB->anim = anim;
    heroA->anim = anim;
    partner->unk50 = 0;
    heroB->unk50 = 0;
    heroA->unk50 = 0;
    partner->frame = 0x100;
    heroB->frame = 0x100;
    heroA->frame = 0x100;
    body->state = hero_pair_pose_b_mode;
    heroB->count = 0;
    heroA->count = 0;
    schedule_pose_task(partner);
    return 1;
}

static inline void *tracked_obj(void)
{
    return gWorld->trackedObj;
}

/* Sets up the hero pair for the pose mode: sets the party flags in the world mode, places both heroes
   at their targets beside the tracked object, starts their motion and their pose, sets each sprite's
   flip from its span, and hands over to hero_a_anim_reset_mirror. */
void hero_pair_pose_b_mode(struct HeroBody *body)
{
    struct Hero *hero_b;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 noPose;
    s16 *span;

    gWorld->unk0E = 3;
    ((struct HeroPoseFlagsB *)&gWorld->modeByte)->high2 =
        (((struct PartyFlagsLow6 *)&gParty[0xB])->low6 & 1)
        + (((struct PartyFlagsHigh6 *)&gParty[0xD])->high6 & 1) * 2;
    body_a = &gWorld->heroA->body;
    hero_b = gWorld->heroB;
    body_b = &hero_b->body;
    partner = body->partner;
    noPose = -1;
    set_slot_value(0x53, noPose);

    if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
    {
        place_targets(body_b, (s16)obj_last_x(tracked_obj()) + 0xC, (s16)obj_last_y(tracked_obj()) + 0x64, 0, noPose);
        set_motion_start(body_b, 0x200);
    }
    body_b->spanY = ((partner->targetY / 0x100) << 16) | (u16)(body_b->targetY / 0x100);
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action(body_b, 0, 0x2002, 0);
        else
            sprite_set_action(body_b, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &body_b->spanA)[0] >= span[1];
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        body_b->state = 0;
        enter_finish_rebuild(body_b);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        place_targets(body_a, (s16)obj_last_x(tracked_obj()) + 0x50, (s16)obj_last_y(tracked_obj()) + 0x64, 0, -1);
        set_motion_start(body_a, 0x200);
    }
    body_a->spanY = ((partner->targetY / 0x100) << 16) | (u16)(body_a->targetY / 0x100);
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->data->poseIndex == -1)
            sprite_set_action(body_a, 0, 0x2002, 0);
        else
            sprite_set_action(body_a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &body_a->spanA)[0] >= span[1];
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    body->state = hero_a_anim_reset_mirror;
}

/* Idle step: once hero B is idle, hero A (if on the field) restarts its rate and progress and loses its active flag, then hands the body to hero_a_spawn_child. */
void hero_a_step16_when_b_idle(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;

    if (gWorld->heroB->body.state == 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_spawn_child;
    }
}

/* State of a hero pair scene: advances hero A's motion; once it's done, plays sound 0xAF, puts A
 * in anim 0x2036 (when drawn) and spawns its linked child sprite 0x208A, drawn 3 above A
 * (sprite->unkE), 14 px further on X and 16 px higher. Then waits in hero_a_child_anim_then_done. */
void hero_a_spawn_child(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *child;

    state_stack_advance_progress(body_a);
    if ((hero_a->body.flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        set_slot_value(0xAF, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action(body_a, 0, 0x2036, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        child = obj_spawn_linked(body_a, 0x208A, 0);
        ((struct HeroChildFlagBits *)&child->flags)->bit0 = 1;
        ((struct HeroChildFlagBits *)&child->flags)->bit2 = 1;
        child->sprite->unkE = body_a->sprite->unkE + 3;
        child->posX += 14 << 8;
        child->posZ += 16 << 8;
        body->state = hero_a_child_anim_then_done;
    }
}

/* State of a hero pair scene: waits for hero A's animation to finish, then plays sound 0x158,
 * puts A (anim 0x2036) and its child sprite into action 1, starts an 80-frame motion for A,
 * clears unk9C/unkA0 and the timer's top 4 bits, and moves on to hero_a_press_pose_cdbd4. */
void hero_a_child_anim_then_done(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;

    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x158, -1);
        if (HERO_MODE_ACTIVE(hero_a->body.mode))
        {
            sprite_set_action(body_a, 1, 0x2036, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 80);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        sprite_set_action(body_a->child, 1, 0, 0);
        ((struct HeroSpriteBits *)&body_a->child->sprite->flags)->mode = 0;
        body_a->unk9C = 0;
        body_a->unkA0 = 0;
        body_a->timer = body_a->timer & 0xFFF;
        body->state = hero_a_press_pose_cdbd4;
    }
}

void set_motion_offsets(struct HeroBody *body, u32 offsets);
void obj_release(struct HeroBody *body);
void hero_a_child_place_on_b(struct HeroBody *body);
void hero_a_spawn_linked_child(struct HeroBody *body);
void hero_a_press_pose_cdbd4(struct HeroBody *body)
{
    struct Hero *hero_a;
    struct HeroBody *a;
    struct HeroBody *b;
    struct HeroBody *partner;
    s32 start;
    s32 full;

    hero_a = gWorld->heroA;
    a = &hero_a->body;
    b = &gWorld->heroB->body;
    partner = body->partner;
    start = 0;
    full = 0x4000;
    state_stack_advance_progress(a);

    if (a->progress < full)
        ((struct HeroFlagBits *)&a->flags)->active = 0;

    if ((a->timer >> 12) != 0)
        goto after_zero;

    {
        register u32 r asm("r1");
        s32 x = start;

        if (x < 0)
            x = 0;
        if (x > 0x7FFF)
            x = 0x7FFF;
        if (a->step <= x)
        {
            s32 t = a->progress;

            r = 1;
            if (t >= x)
                goto reached;
        }
        r = 0;
    reached:
        if (r)
        {
            if ((gWorld->flagsC & 8) != 0)
                frames_dim(a, b, partner);
            else
                frames_full(a, b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }
    }

    if (step_in_window(a, start, full))
    {
        set_body_part(a, 1, 0x1E, 0, 1);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
            a->timer = (a->timer & 0xFFF) | 0x2000;
    }

    if ((a->timer >> 12) != 0)
        goto after_zero;

    if (step_reached(a, full))
    {
        world_mode_set_bit4();
        a->timer = (a->timer & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a, b, partner);
        else
            frames_full(a, b, partner);
        display_flush();
        obj_free_parts(a);
        goto after_zero;
    }

    if (a->progress > full)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_set_bit4();
    if (world_mode_bit3())
        goto after_zero;

    a->timer = (a->timer & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(a, b, partner);
    else
        frames_full(a, b, partner);
    display_flush();
    obj_free_parts(a);

after_zero:
    {
        s32 tmode = a->timer >> 12;
        if (tmode != 0 && step_in_window(a, start, full) && tmode == 2)
        {
            s32 n = a->unk9C++;
            s32 limit;
            if ((gWorld->unk2BF & 0xC0) == 0)
                limit = 8 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x70, n + 0xF);
            else if ((gWorld->unk2BF & 0xC0) == 0x40)
                limit = 0x14 - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(400, n + 0x15);
            else
                limit = 0x1E - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(900, n + 0x1F);
            if (a->unkA0 < limit)
            {
                a->unkA0++;
                body_set_pose(3, a, 0, -0x20);
            }
            a->timer &= 0xFFF;
        }
    }

    if ((a->flags & 0x20) != 0)
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_full(a, b, partner);
        else
            frames_full(a, b, partner);
        display_flush();
        obj_free_parts(a);
        if (a->unkA0 > 0)
        {
            b->unkA4 = 0;
            obj_release(a->child);
            if (HERO_MODE_ACTIVE(a->mode))
                a->state = hero_a_spawn_linked_child;
        }
        else
        {
            set_slot_value(0xAE, -1);
            if (HERO_MODE_ACTIVE(a->mode))
            {
                sprite_set_action(a, 2, 0x2036, 0);
                ((struct HeroSpriteBits *)&a->sprite->flags)->mode = 1;
            }
            sprite_set_action(a->child, 1, 0x2092, 0);
            ((struct HeroChildFlagBits *)&a->child->flags)->bit0 = 0;
            ((struct HeroSpriteBits *)&a->child->sprite->flags)->mode = 0;
            if (HERO_MODE_ACTIVE(a->child->mode))
            {
                struct HeroBody *child;
                u16 height;
                s32 dx = (b->posX - a->posX) / 0x200;
                place_targets(a->child, a->targetX / 0x100 + a->ofsX + dx,
                              a->targetY / 0x100 + a->ofsY, 0, -1);
                child = a->child;
                height = 0x28;
                child->height = height;
                set_motion_offsets(a->child, 0x500);
            }
            body->state = hero_a_child_place_on_b;
        }
    }
}
