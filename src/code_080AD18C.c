#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_regroup.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "hero/hero_inline.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct HeroBody
{
    struct HeroBody *next;
    u8 filler04[0x08 - 0x04];
    struct Sprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct ActorPart *data;
    struct HeroBody *partner;
    struct HeroBody *child;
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
    u8 order;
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
    u8 filler94[0x9C - 0x94];
    u32 place;
    s32 counter;
    u32 unkA4;
    s32 unkA8;
    s16 step;
    u16 timer;
    u8 filler0B0[0xB2 - 0xB0];
    u16 vel;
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


#define KEY_A 1
#define KEY_B 2

extern struct World *gWorld;

// World.flags: slow everything down while a timed press is due.
#define WORLD_SLOW_TIMING 8

// HeroBody.flags: the hero's motion has finished.
#define HERO_MOTION_DONE 0x20

// The top four bits of HeroWork.timing hold the result of a timed button press.
#define TIMING_PENDING 0
#define TIMING_MISSED  1
#define TIMING_HIT     2
#define TIMING_RESULT(timer) (((timer) >> 12) & 0xF)
#define WITH_TIMING_RESULT(timer, result) (((timer) & 0xFFF) | ((result) << 12))

// HeroBody.progress at which a jump lands.
#define STEP_LANDING 0x4000

// HeroSprite.flags: the current animation has finished.
#define HERO_SPRITE_ANIM_DONE 8

// HeroBody.mode: the hero is in play (bits 1-2 are 1 or 2).
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)


/* Step 16 of hero A, once hero B is idle: if A is in one of its two walking modes (mode & 6 is 2 or 4)
   it restarts its move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; then this body
   moves on to hero_a_active_anims. */
void hero_a_step_16_b_idle(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    if (body_b->state == 0)
    {
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->rate = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x10);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body->state = hero_a_active_anims;
    }
}

// Steps hero A's motion; once it has finished, plays sound slot 0x65 and starts each hero in play
// on action 0 (A: 0x2032, B: 0x2061) with sprite mode 1, then goes on to hero_b_place_from_a.
void hero_a_active_anims(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->slots[HERO_SLOT_B]->body;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((hero_a->body.flags & HERO_MOTION_DONE) != 0)
    {
        set_slot_value(0x65, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2032, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 1;
        }
        body->state = hero_b_place_from_a;
    }
}

// Once hero B's animation ends: if B is in play, it moves (speed 0x200) to 12 px right of hero A's
// target (A's sprite offsets added); then B's timed-press result is cleared and the body goes on
// to hero_b_step_end_d354.
void hero_b_place_from_a(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->slots[HERO_SLOT_A];
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 x;
    s32 y;
    s32 z;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_b->body.mode))
        {
            x = body_a->targetX / 0x100 + body_a->ofsX + 0xC;
            y = body_a->targetY / 0x100 + body_a->ofsY;
            z = body_a->targetZ / 0x100;
            place_targets((struct Actor *)body_b, x, y, z, -1);
            set_motion_start((struct Actor *)body_b, 0x200);
        }
        HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_PENDING);
        body->state = hero_b_step_end_d354;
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
    if (HERO_WORK(a)->step <= x)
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
        t = HERO_WORK(a)->step;
        r = 1;
        if (t <= hi)
            goto done;
    }
    r = 0;
done:
    return r;
}

/* Slow frame values for the three body chains, 6 for every listed sprite. */
static inline void frames_slow(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x66;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 6;
        p = p->next;
    }
}

/* Full frame values for the three body chains, 0x10 for every listed sprite. */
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
            p->sprite->animSpeed = 0x10;
        p = p->next;
    }
}

/* Hero B's jump with a timed press of A: seven frames before the landing the game slows down
   (with WORLD_SLOW_TIMING) and the prompt appears; from six frames before to four after it the
   A icon shows over hero A and A is a hit. Any press outside that window, B, or no press at all
   is a miss. A hit regroups the pair at the landing; after a miss hero B moves on to the
   tracked object. */
void hero_b_step_end_d354(struct HeroBody *body)
{
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 windowEnd;
    s32 landing;
    s32 rate;
    s32 promptStart;
    s32 windowStart;
    void (*next)(struct HeroBody *);

    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    body_b = &gWorld->slots[HERO_SLOT_B]->body;
    partner = body->partner;
    windowEnd = STEP_LANDING;
    landing = STEP_LANDING;
    step_motion((struct Actor *)body_b);
    rate = body_b->rate;
    promptStart = windowEnd + rate * -7;
    windowStart = windowEnd - (((rate << 1) + rate) << 1);
    windowEnd += rate << 2;

    if (body_b->progress < windowEnd)
    {
        ((struct HeroFlagBits *)&body_b->flags)->active = 0;
    }

    if (TIMING_RESULT(HERO_WORK(body_b)->timing) != TIMING_PENDING)
        goto judged;

    if (step_reached(body_b, promptStart))
    {
        if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
            frames_slow(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(body_b, windowStart, windowEnd))
    {
        set_body_part((struct SpriteObj *)body_a, 1, 0, -0x28, 2);
        if ((gSys.keys[1].pressed & KEY_A) != 0)
        {
            body_set_pose(3, body_a, 0x18, -0x18);
            HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_HIT);
        }
    }

    if (TIMING_RESULT(HERO_WORK(body_b)->timing) != TIMING_PENDING)
        goto judged;

    /* the window has passed without a press */
    if (step_reached(body_b, windowEnd))
    {
        world_mode_set_bit4();
        HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_MISSED);
        if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        goto judged;
    }

    if (body_b->progress > windowEnd)
        goto judged;

    /* a press too early, or B */
    if ((gSys.keys[1].pressed & KEY_A) == 0)
        if ((gSys.keys[1].pressed & (KEY_A | KEY_B)) == 0)
            goto judged;

    world_mode_set_bit4();
    if ((gWorld->mode.bits.m2 & ~1) != 0)
        goto judged;

    HERO_WORK(body_b)->timing = WITH_TIMING_RESULT(HERO_WORK(body_b)->timing, TIMING_MISSED);
    if ((gWorld->flagsC.byte & WORLD_SLOW_TIMING) != 0)
        frames_full(body_a, body_b, partner);
    else
        frames_full(body_a, body_b, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)body_a);
    body_set_pose(6, body_a, 0x18, -0x18);

judged:
    {
        s32 result = TIMING_RESULT(HERO_WORK(body_b)->timing);
        if (result != TIMING_PENDING && step_in_window(body_b, landing, windowEnd) && result > TIMING_MISSED)
        {
            HERO_WORK(body_b)->timing &= 0xFFF;
            next = pair_regroup;
            body->state = next;
            next(body);
            return;
        }
    }

    if ((body_b->flags & HERO_MOTION_DONE) == 0)
        return;

    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 6, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 1;
    }
    if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 7, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body->state = hero_b_follow_tracked_object;
}

/* Waits for hero B's animation to finish, then moves B 16 px left, starts animation 0x2061 on it and sends
   it toward 24 px left of the tracked object's last position (at its sprite's y offset, 40 px up), then
   continues in hero_b_enter_side. */
void hero_b_follow_tracked_object(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *body_b = &hero_b->body;
    s32 x;
    s32 y;

    if ((body_b->sprite->flags.byte & HERO_SPRITE_ANIM_DONE) != 0)
    {
        s32 moved = body_b->x - 0x1000;
        body_b->x = moved;
        body_b->targetX = moved;
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 8, 0x2061, 0);
            body_b->sprite->flags.bits.mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            s32 spriteOfsY = body_b->sprite->y;
            x = (s16)obj_last_x(tracked_obj()) - 0x18;
            y = (s16)obj_last_y(tracked_obj()) + spriteOfsY;
            place_targets((struct Actor *)body_b, x, y, 0, -1);
            { u16 height = 0x28; body_b->height = height; }
            set_motion_offsets((struct Actor *)body_b, 0x600);
        }
        body->state = hero_b_enter_side;
    }
}
