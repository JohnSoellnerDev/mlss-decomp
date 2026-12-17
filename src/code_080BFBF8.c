#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_anim_start.h"
#include "hero/sprite_fx.h"
#include "script/slot_values.h"
#include "system/agb_main.h"

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.flags bit set by state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* HeroBody.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)

extern struct World *gWorld;
extern u8 gSys[];
extern const s8 gHandOverJitterStart[][2]; /* x, y jitter for the first frames */
extern s8 gHandOverDriftRange[];
extern const u8 gHandOverLimitTable[];

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);


/* Once hero A's progress is done, the partner link is released (sound 0x30) and the hand-over
   starts: hero A takes its pose, rises to height 8 at its target (hovering 0x18) over 15 frames, and
   hero B walks under it over 12 frames. Then hero_b_after_hand_over takes over. */
void hero_a_hand_over(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroBody *partner = body->partner;

    state_stack_advance_progress((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        partner->unkA8 = 0;
        set_slot_value(0x30, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_a, 5, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            s32 x = body_a->targetX / 0x100 + body_a->ofsX;
            s32 y = body_a->targetY / 0x100 + body_a->ofsY;
            u16 hover_height;
            place_targets((struct Actor *)body_a, x, y, 8, -1);
            hover_height = 0x18;
            body_a->height = hover_height;
            set_motion_offsets((struct Actor *)body_a, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->handle = HERO_RATE_FRAMES(0xF);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            s32 x = body_a->targetX / 0x100 + body_a->ofsX;
            s32 y = body_a->targetY / 0x100 + body_a->ofsY;
            place_targets((struct Actor *)body_b, x, y, 0, -1);
            set_motion_start((struct Actor *)body_b, 0x400);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->handle = HERO_RATE_FRAMES(0xC);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_b_after_hand_over;
    }
}

/* State after the hand-over: steps both heroes, and once hero B's flag 0x20 is set, switches hero B's
 * sprite to action 0xA when it is in step mode 2 or 4, turns the sprite's mode bit on and flips it
 * to face the other way, then moves on to hero_a_active_setup. */
void hero_b_after_hand_over(struct HeroBody *body)
{
    struct HeroBody *heroBodyA = &gWorld->heroA->body;
    struct HeroBody *heroBodyB = &gWorld->heroB->body;

    step_motion((struct Actor *)heroBodyA);
    step_motion((struct Actor *)heroBodyB);
    if ((heroBodyB->flags & 0x20) != 0)
    {
        if ((heroBodyB->mode & 6) == 2 || (heroBodyB->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBodyB, 0xA, 0x2062, 0);
            ((struct HeroSpriteBits *)&heroBodyB->sprite->flags)->mode = 1;
        }
        ((struct HeroMirrorBits *)&heroBodyB->sprite->mirror)->flip = 1;
        body->state = hero_a_active_setup;
    }
}

/* Moves hero A until its motion is done. Then hero A plays action 8 (sprite 0x2033) and hero B
   plays action 0x10 (sprite 0x2062), no longer mirrored. Hero A sets off at speed 0x180 toward its
   data target, offset by (0x10, 0x18, 8), and hero_b_take_a_position takes over. */
void hero_a_active_setup(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroData *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    step_motion((struct Actor *)body_a);
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 8, 0x2033, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action((struct SpriteObj *)body_b, 0x10, 0x2062, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->data;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = (fixedX >> 8) + 0x10;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = (fixedY >> 8) + 0x18;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = (fixedH >> 8) + 8;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            set_motion_start((struct Actor *)body_a, 0x180);
        }
        body->state = hero_b_take_a_position;
    }
}

/* Hero B rides along with hero A (same x and y) while A moves. When A's motion is done (sound 0x2B), A is
   placed at its target and jumps (peak 0x20 above it, offsets 0x500) into action 5; hero B (sound 0x38)
   plays action 0x11 with sprite 0x2062 and waits in hero_b_visible_place. */
void hero_b_take_a_position(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroData *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    step_motion((struct Actor *)body_a);
    body_b->posX = body_a->posX;
    body_b->posY = body_a->posY;
    if ((body_a->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x2b, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            data = body_a->data;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = fixedX >> 8;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = fixedY >> 8;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = fixedH >> 8;
            place_targets((struct Actor *)body_a, x, y, h, -1);
            fixedH = body_a->data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            body_a->height = (fixedH >> 8) + 0x20;
            set_motion_offsets((struct Actor *)body_a, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            body_a->state = 0;
            start_action_5((struct Actor *)body_a);
        }
        body = body_b;
        set_slot_value(0x38, -1);
        if (HERO_MODE_ACTIVE(body->mode))
        {
            sprite_set_action((struct SpriteObj *)body, 0x11, 0x2062, 0);
            ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 1;
        }
        body_b->unk74 = 0;
        body_b->unk75 = 0;
        body->state = hero_b_visible_place;
    }
}

/* Waits for hero B's animation (action 0x11) to finish. Then hero B is placed at its data target
   and jumps (peak 0x20 above it, offsets 0x500) into action 5, like hero A in
   hero_b_take_a_position. */
void hero_b_visible_place(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroData *data;
    s32 fixedX;
    s32 fixedY;
    s32 fixedH;
    s32 x;
    s32 y;
    s32 h;

    if ((body_b->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            data = body_b->data;
            fixedX = data->targetX;
            if (fixedX < 0)
                fixedX += 0xFF;
            x = fixedX >> 8;
            fixedY = data->targetY;
            if (fixedY < 0)
                fixedY += 0xFF;
            y = fixedY >> 8;
            fixedH = data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            h = fixedH >> 8;
            place_targets((struct Actor *)body_b, x, y, h, -1);
            fixedH = body_b->data->targetH;
            if (fixedH < 0)
                fixedH += 0xFF;
            body_b->height = (fixedH >> 8) + 0x20;
            set_motion_offsets((struct Actor *)body_b, 0x500);
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->state = 0;
            start_action_5((struct Actor *)body_b);
        }
    }
}

/* Links the partner to hero B: a partner already on the ground joins at once
   (hero_a_join_partner_next). Spawns effect 0x5DF at hero B, gives it action 4, starts an
   8-frame progress and moves on to hero_b_follow_partner. */
void link_partner_and_hero_b(struct HeroBody *body)
{
    struct HeroBody *body_b = &gWorld->heroB->body;
    struct HeroBody *partner = body->partner;

    partner->unkA8 = 1;
    if (partner->targetZ == 0)
    {
        if (HERO_MODE_ACTIVE(partner->mode))
        {
            partner->state = hero_a_join_partner_next;
        }
    }
    effect_spawn_at(0x5DF, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, (struct ActorObj *)body_b);
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        sprite_set_action((struct SpriteObj *)body_b, 4, 0x2062, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    body_b->unk74 = 0;
    body_b->unk75 = 0;
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->handle = HERO_RATE_FRAMES(8);
        body_b->progress = 0;
        ((struct HeroFlagBits *)&body_b->flags)->active = 0; /* HERO_FLAG_PROGRESS_DONE */
    }
    body->state = hero_b_follow_partner;
}

static inline s32 rand_span(s32 lo, s32 hi)
{
    return rand_below(hi - lo, mt19937_next());
}

/* Hero B follows the partner: the partner may join when it is low enough, hero B is placed on the
   partner's target and takes its pose, hero A gets its jitter, then the timer decides the next state. */
void hero_b_follow_partner(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    s16 count;
    s32 jitterX;
    s32 jitterY;
    s32 limit;

    state_stack_advance_progress((struct Actor *)body_b);
    if ((u32)partner->unkA8 != 0)
    {
        if ((partner->targetZ << 6) < body_b->ofsZ * body_b->progress)
        {
            if (HERO_MODE_ACTIVE(partner->mode))
                partner->state = hero_a_join_partner_next;
        }
    }
    if ((body_b->flags & 0x20) == 0)
        return;
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        place_targets((struct Actor *)body_b, partner->targetX / 0x100 + partner->ofsX, partner->targetY / 0x100 + partner->ofsY, 0, -1);
        body_b->height = 0x20;
        set_motion_offsets((struct Actor *)body_b, 0x600);
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        if (body_b->data->poseIndex == -1)
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x2000, 0);
        else
            sprite_set_action((struct SpriteObj *)body_b, 5, 0x204D, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        sprite_set_action((struct SpriteObj *)body_a, 6, 0x2025, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
    }
    count = body_a->unkAE & 0xFFF;
    if ((u16)count <= 2)
    {
        body_a->jitterX = gHandOverJitterStart[count][0];
        body_a->jitterY = gHandOverJitterStart[body_a->unkAE & 0xFFF][1];
    }
    else
    {
        const s8 *range = gHandOverDriftRange;

        if (range[0] < range[2])
            jitterX = range[0] + rand_below(range[2] - range[0], mt19937_next());
        else
            jitterX = range[2] + rand_below(range[0] - range[2], mt19937_next());
        body_a->jitterX = jitterX;
        if (range[1] < range[3])
            jitterY = range[1] + rand_below(range[3] - range[1], mt19937_next());
        else
            jitterY = range[3] + rand_below(range[1] - range[3], mt19937_next());
        body_a->jitterY = jitterY;
    }
    body_a->unkAE++;
    limit = gHandOverLimitTable[gWorld->flags2BF >> 6];
    if (limit != 0 && limit <= (body_a->unkAE & 0xFFF))
    {
        if (HERO_MODE_ACTIVE(body->mode))
            body->state = hero_b_active_place_and_finish;
    }
    else
        body->state = hero_b_step_and_release;
}

/* Steps hero B's motion. Once its step and progress reach wideHi / wideLo (14-bit fixed point), the
   partner link is released and hero B takes its pose; while still linked, the partner moves on as
   soon as it is above hero B. A or B skips to the active place. When hero B's motion ends, hero A
   gets its step rate and the pair goes on to the timer step. */
void hero_b_step_and_release(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    u32 wide_lo;
    u32 wide_hi;
    u32 *link;
    s32 reached;
    s32 release_step;
    s32 top_z;
    s32 progress;

    step_motion((struct Actor *)body_b);
    wide_lo = hero_b->body.arcSpeed;
    wide_hi = hero_b->body.unk98;
    release_step = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(wide_hi << 14, wide_lo);
    if (hero_b->body.step > release_step)
        reached = FALSE;
    else
    {
        progress = hero_b->body.progress;
        reached = TRUE;
        if (progress < release_step)
            reached = FALSE;
    }
    link = &partner->unkA8;
    if (reached != FALSE)
    {
        if (*link != 0)
        {
            *link = 0;
            body_set_pose(6, body_b, 0x2E, 8);
            ((struct HeroDataFlagBits *)&partner->data->flags111)->partnerLinked = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x2000, 0);
            else
                sprite_set_action((struct SpriteObj *)body_b, 6, 0x204D, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
        }
    }
    if (*link != 0)
    {
        top_z = body_b->posZ + body_b->ofsZ;
        if (partner->targetZ < top_z)
        {
            if ((partner->mode & 6) == 2 || (partner->mode & 6) == 4)
                partner->state = hero_a_join_partner_next;
        }
    }
    if ((((struct SysKeys3E *)gSys)->keys & (A_BUTTON | B_BUTTON)) != 0)
    {
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            body->state = hero_b_active_place_and_finish;
        set_slot_value(0xD0, -1);
    }
    if ((body_b->flags & 0x20) != 0)
    {
        set_slot_value(0x2E, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_b, 0, -1, 0);
            ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0xC);
            body_a->progress = 0;
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;
        }
        body_a->unkAE &= 0xFFF;
        body->state = hero_pair_timer_step_06f0;
    }
}

/* World mode bits 4-5: set bit 4. */
static inline void world_mode_or1(void)
{
    ((struct HeroWorldModeBits *)&gWorld->modeByte)->mode |= 1;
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

/* Window frame values for the three body chains, layer 4 for every listed sprite. */
static inline void frames_win(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x40;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x40;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x40;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 4;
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
            p->sprite->frame = 0x10;
        p = p->next;
    }
}

/* Hero pair timer step: frame and layer values at the marks of hero A's step, hero A's pose on the
   A key, the timer phase, then the next states of both heroes. */
void hero_pair_timer_step_06f0(struct HeroBody *body)
{
    struct HeroBody *heroA;
    struct HeroBody *heroB;
    struct HeroBody *partner;
    s32 markA;
    s32 markA2;
    s32 markB;
    s32 rate;
    s32 lower;
    void (*fn)(struct HeroBody *);

    heroA = &gWorld->heroA->body;
    heroB = &gWorld->heroB->body;
    partner = body->partner;
    markA = 0x4000;
    markB = 0x4000;
    state_stack_advance_progress((struct Actor *)heroA);
    rate = (s16)heroA->handle;
    lower = markA - rate * 12;
    markA += rate * heroA->jitterX;
    markA2 = markA;
    markB += rate * heroA->jitterY;

    if (heroA->progress < markB)
    {
        ((struct HeroFlagBits *)&heroA->flags)->active = 0;
    }

    if ((heroA->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, lower))
    {
        if ((gWorld->flagsC & 8) != 0)
            frames_win(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        sprite_objects_draw_obj_tiles(0x4C, 0xC);
    }

    if (step_in_window(heroA, markA, markB))
    {
        set_body_part((struct SpriteObj *)heroA, 1, -0x18, 0, 0);
        if ((((struct SysKeys3E *)gSys)->keys & 1) != 0)
        {
            body_set_pose(1, heroA, -0x2A, 0);
            obj_free_parts((struct SpriteObj *)heroA);
            world_mode_or1();
            if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) == 0)
            {
                if ((gWorld->flagsC & 8) != 0)
                    frames_full(heroA, heroB, partner);
                else
                    frames_full(heroA, heroB, partner);
                display_flush();
            }
            heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x2000;
        }
    }

    if ((heroA->unkAE >> 12) != 0)
        goto after_zero;

    if (step_reached(heroA, markB))
    {
        world_mode_or1();
        heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(heroA, heroB, partner);
        else
            frames_full(heroA, heroB, partner);
        display_flush();
        obj_free_parts((struct SpriteObj *)heroA);
        goto after_zero;
    }

    if (heroA->progress > markB)
        goto after_zero;

    if ((((struct SysKeys3E *)gSys)->keys & 1) == 0)
    {
        if ((((struct SysKeys3E *)gSys)->keys & 3) == 0)
            goto after_zero;
    }

    world_mode_or1();
    if ((((struct HeroWorldModeBits *)&gWorld->modeByte)->m2 & ~1) != 0)
        goto after_zero;

    heroA->unkAE = (heroA->unkAE & 0xFFF) | 0x1000;
    if ((gWorld->flagsC & 8) != 0)
        frames_full(heroA, heroB, partner);
    else
        frames_full(heroA, heroB, partner);
    display_flush();
    obj_free_parts((struct SpriteObj *)heroA);
    body_set_pose(6, heroA, -0x2A, 0);

after_zero:
    {
        s32 tmode = heroA->unkAE >> 12;
        if (tmode != 0 && step_in_window(heroA, markA2, markB) && tmode > 1)
        {
            heroA->unkAE &= 0xFFF;
            fn = hero_a_effect_link_rate_next;
            body->state = fn;
            fn(body);
            return;
        }
    }

    if (step_reached(heroA, markA))
    {
        if ((heroA->mode & 6) == 2 || (heroA->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroA, 1, 0x2025, 0);
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        }
    }

    if ((heroA->flags & 0x20) == 0)
        return;

    partner->unkA8 = 0;
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)heroB, 0xF, 0x2062, 0);
        ((struct HeroSpriteBits *)&heroB->sprite->flags)->mode = 1;
    }
    if ((heroB->mode & 6) == 2 || (heroB->mode & 6) == 4)
        heroB->state = hero_b_start_anim_f;
    body = heroA;
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0x2024, 0);
        ((struct HeroSpriteBits *)&body->sprite->flags)->mode = 1;
    }
    body->state = hero_a_visible_place_finish;
}
