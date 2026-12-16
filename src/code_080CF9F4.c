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
#include "struct/key_state.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;
extern u8 *gParty;

void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void set_motion_start(struct HeroBody *body, u32 speed);
void enter_finish_rebuild(struct HeroBody *body);
void resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, const u8 *e);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct HeroBody *owner);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);

extern struct KeyState gSys;

struct WorldModeBits
{
    u8 lo4 : 4;
    u8 f45 : 2;
    u8 hi2 : 2;
} __attribute__((packed));

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

void set_body_part(struct HeroBody *body, u32 kind, s32 x, s32 y, u32 extra);
void body_set_pose(u32 kind, struct HeroBody *body, s32 x, s32 y);
void obj_free_parts(struct HeroBody *body);
void display_flush(void);
void sprite_objects_draw_obj_tiles(u32 a, u32 b);
void obj_release(struct HeroBody *body);
void obj_stop(struct HeroBody *body);
void body_step_if_near_hero_a(struct HeroBody *body);
void hero_a_place_targets_anim5(struct HeroBody *body);
void hero_a_spawn_linked_child(struct HeroBody *body);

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

/* The span's start is at or past its end. */
static inline u32 span_done(struct HeroSpan *span)
{
    return span->a >= span->b;
}

/* Dimmed frame values (0x4C) for the three body chains, layer 4 for every listed sprite. */
static inline void frames_dim(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->frame = 0x4C;
        p = p->child;
    }
    p = (struct HeroBody *)(struct DrawNode *)gWorld->layers;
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
    p = (struct HeroBody *)(struct DrawNode *)gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->frame = 0x10;
        p = p->next;
    }
}

/* Hero A releases its body: it copies the body's step, rate and progress, then (while the mode bits
   0xC0 are set) runs its step window, where the A key sets the top nibble of its timer (a pending
   command, low 12 bits kept). A pending command of 2 hands the hero on to hero_a_place_targets_anim5
   or body_step_if_near_hero_a. Once the body's flag 0x20 is set, the contact is dropped, the body is
   released, and both heroes get their targets, sprite actions and finish rebuild again. */
void hero_a_release_body_cf9f4(struct HeroBody *body)
{
    s32 stepLo;
    s32 stepLoAfter;
    s32 stepEnd;
    struct Hero *hero_a;
    struct HeroBody *body_a;
    struct HeroBody *body_b;
    struct HeroBody *partner;
    s32 rate;
    s32 leadStep;

    hero_a = gWorld->heroA;
    body_a = &hero_a->body;
    body_b = &gWorld->heroB->body;
    partner = body->partner;
    stepEnd = 0x4000;
    step_motion(body);
    body_a->step = body->step;
    body_a->handle = body->handle;
    body_a->progress = body->progress;

    if ((gWorld->modeByte & 0xC0) != 0)
    {
        rate = (s16)body_a->handle;
        leadStep = rate * 2;
        stepLo = rate << 2;
        stepLoAfter = stepLo;
        stepEnd = rate * 9;

        if (body_a->progress < stepEnd)
            ((struct HeroFlagBits *)&body_a->flags)->active = 0;

        if ((body_a->unkAE >> 12) != 0)
            goto after_zero;

        if (step_reached(body_a, leadStep))
        {
            if ((gWorld->flagsC & 8) != 0)
                frames_dim(body_a, body_b, partner);
            else
                frames_full(body_a, body_b, partner);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(body_a, stepLo, stepEnd))
        {
            set_body_part(body_a, 0xFF000001, 0x18, -0x18, 0);
            if ((gSys.unk3E & 1) != 0)
            {
                body_set_pose(7, body_a, 0x20, -0x20);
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
                body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x2000;
            }
        }

        if ((body_a->unkAE >> 12) != 0)
            goto after_zero;

        if (step_reached(body_a, stepEnd))
        {
            world_mode_set_bit4();
            body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
            if ((gWorld->flagsC & 8) != 0)
                frames_full(body_a, body_b, partner);
            else
                frames_full(body_a, body_b, partner);
            display_flush();
            obj_free_parts(body_a);
            goto after_zero;
        }

        if (body_a->progress > stepEnd)
            goto after_zero;

        if ((gSys.unk3E & 0xFF000001) == 0)
        {
            if ((gSys.unk3E & 3) == 0)
                goto after_zero;
        }

        world_mode_set_bit4();
        if ((((struct WorldMode2Bits *)&gWorld->modeByte)->g23 & 0xFFFFFE) != 0)
            goto after_zero;

        body_a->unkAE = (body_a->unkAE & 0xFFF) | 0x1000;
        if ((gWorld->flagsC & 8) != 0)
            frames_full(body_a, body_b, partner);
        else
            frames_full(body_a, body_b, partner);
        display_flush();
        obj_free_parts(body_a);
        body_set_pose(6, body_a, 0x20, -0x20);

    after_zero:
        {
            s32 timerMode = body_a->unkAE >> 12;

            if (timerMode != 0 && step_in_window(body_a, stepLoAfter, stepEnd) && timerMode == 2)
            {
                if (HERO_MODE_ACTIVE(body->mode))
                    body->state = body_step_if_near_hero_a;
                if (HERO_MODE_ACTIVE(body_a->mode))
                    body_a->state = hero_a_place_targets_anim5;
                return;
            }
        }
    }

    if (body_a->unkA0 > 0)
    {
        if (step_reached(body, stepEnd) && (u32)body->unkA8 != 0)
        {
            body->unkA8 = 0;
            if (HERO_MODE_ACTIVE(body_a->mode))
                body_a->state = hero_a_spawn_linked_child;
        }
    }

    if ((body->flags & 0x20) == 0)
        return;

    set_slot_value(0x63, -1);
    ((struct HeroCcBits *)&body->cc)->low = 0x28;
    body->scale = 0x100;
    resolve_contact_action(body, partner, 0, 0, (const u8 *)0x0413428C);
    body->count++;
    if (partner->data->unkF6 > 0 || (partner->data->flags111 & 2))
        effect_spawn_at(0x6A, partner->targetX / 0x100 + partner->ofsX, partner->targetY / 0x100 + partner->ofsY, 0, partner);
    obj_release(body);
    if (body_a->child != 0)
        return;
    if (body_a->unkA0 > 0)
        return;

    ((struct HeroDataFlagBits *)&partner->data->flags111)->partnerLinked = 0;
    if (partner->data->unkF6 == 0)
        obj_stop(partner);

    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        place_targets(body_b, body_b->data->targetX / 0x100, body_b->data->targetY / 0x100, body_b->data->targetH / 0x100, -1);
        set_motion_start(body_b, 0x400);
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        struct HeroSpan *span;

        if (body_b->data->poseIndex == -1)
            sprite_set_action(body_b, 0, 0x2002, 0);
        else
            sprite_set_action(body_b, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = (span = &body_b->span)->a >= span->b;
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_b->mode))
    {
        body_b->state = 0;
        enter_finish_rebuild(body_b);
    }

    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        place_targets(body_a, body_a->data->targetX / 0x100, body_a->data->targetY / 0x100, body_a->data->targetH / 0x100, -1);
        set_motion_start(body_a, 0x400);
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        struct HeroSpan *span;

        if (body_a->data->poseIndex == -1)
            sprite_set_action(body_a, 0, 0x2002, 0);
        else
            sprite_set_action(body_a, 0, 0x204F, 0);
        ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = (span = &body_a->span)->a >= span->b;
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    if (HERO_MODE_ACTIVE(body_a->mode))
    {
        body_a->state = 0;
        enter_finish_rebuild(body_a);
    }
}
