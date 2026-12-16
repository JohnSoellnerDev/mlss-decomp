#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit set by step_motion / state_stack_advance_progress once progress passes 0x3FFF. */
#define HERO_FLAG_PROGRESS_DONE 0x20

/* HeroBody.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)

extern struct World *gWorld;

void step_motion(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void hero_a_child_fade_b_step30(struct HeroBody *body);
void hero_b_follow_tracked(struct HeroBody *body);
void state_stack_advance_progress(struct HeroBody *body);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void set_motion_start(struct HeroBody *body, u32 speed);
void hero_b_child_follow_partner(struct HeroBody *body);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_offsets(struct HeroBody *body, u32 offsets);

static inline void *tracked_obj(void)
{
    return gWorld->focus24C;
}

/* Moves hero A's child until its motion is done. Then sound 0x9C plays and an active child jumps
   (height 0x28, offsets 0x500) to hero B's spot: 6 px right of hero B's target plus its offsets, at
   height 0xC. hero_a_child_fade_b_step30 takes over. */
void hero_a_child_place_on_b(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroBody *body_b = &gWorld->heroB->body;
    u16 height;
    struct HeroBody *child;

    step_motion(body_a->child);
    if ((body_a->child->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0x9C, -1);
        if (HERO_MODE_ACTIVE(body_a->child->mode))
        {
            place_targets(body_a->child, body_b->targetX / 0x100 + body_b->ofsX + 6,
                          body_b->targetY / 0x100 + body_b->ofsY, 0xC, -1);
            child = body_a->child;
            height = 0x28;
            child->height = height;
            set_motion_offsets(body_a->child, 0x500);
        }
        body->state = hero_a_child_fade_b_step30;
    }
}

/* Moves hero A's child (jumping onto hero B) until its motion is done. Then the child stops its
   action and is drawn one priority step in front of hero B (unk75), sound 0x104 plays, hero B plays
   action 0 (sprite 0x2065) and restarts its progress over 30 frames, and hero_b_follow_tracked takes over. */
void hero_a_child_fade_b_step30(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct HeroBody *body_b = &gWorld->heroB->body;

    step_motion(body_a->child);
    if ((body_a->child->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        sprite_set_action(body_a->child, 0, 0, 0);
        ((struct HeroChildFlagBits *)&body_a->child->flags)->bit0 = 0;
        ((struct HeroSpriteBits *)&body_a->child->sprite->flags)->mode = 0;
        body_a->child->unk75 = body_b->unk75 - 1;
        set_slot_value(0x104, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 0, 0x2065, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            body_b->handle = HERO_RATE_FRAMES(0x1E);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = hero_b_follow_tracked;
    }
}

/* Waits out hero B's 30-frame progress window (started by hero_a_child_fade_b_step30). Then sound
   0xA7 plays, hero B plays action 1 (sprite 0x2065) and walks at speed 0x380 to 16 px left of the
   tracked object's last position (its sprite's y offset added), and hero_b_child_follow_partner
   takes over. */
void hero_b_follow_tracked(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    s32 x;
    s32 y;

    state_stack_advance_progress(body_b);
    if ((body_b->flags & HERO_FLAG_PROGRESS_DONE) != 0)
    {
        set_slot_value(0xA7, -1);
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            sprite_set_action(body_b, 1, 0x2065, 0);
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(body_b->mode))
        {
            s32 offsetY = body_b->sprite->unk2;
            x = (s16)obj_last_x(tracked_obj()) - 0x10;
            y = (s16)obj_last_y(tracked_obj()) + offsetY;
            place_targets(body_b, x, y, 0, -1);
            set_motion_start(body_b, 0x380);
        }
        body->state = hero_b_child_follow_partner;
    }
}
