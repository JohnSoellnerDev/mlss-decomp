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
#include "struct/world.h"
#include "struct/hero_body.h"

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct KeyState gSys;

extern struct World *gWorld;

void state_stack_advance_progress(struct HeroBody *body);
void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void place_targets(struct HeroBody *body, s32 x, s32 y, s32 z, s32 w);
void set_motion_start(struct HeroBody *body, u32 speed);
void set_motion_offsets(struct HeroBody *body, u32 offsets);
void hero_b_join_partner(struct HeroBody *body);
void hero_b_set_fall_timers(struct HeroBody *body);
void step_motion(struct HeroBody *body);
void enter_finish_rebuild(struct HeroBody *body);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
u32 resolve_contact_action(struct HeroBody *a, struct HeroBody *b, u32 c, u32 d, u32 e);
void obj_slot_update(struct HeroBody *obj);
void pair_finish_and_rebuild(struct HeroBody *body);

/*
 * Starts hero B's move at its target (body->partner). A target more than 45 px to B's left is out
 * of reach: B only steps 30 px left of its own point (place = 1). Otherwise B moves to the target's
 * point (place = 0). The motion (height 0x28, offsets 0x600) only starts when B stands on the field
 * (mode 2 or 4). Then hero_b_join_partner waits for it.
 */
void hero_b_place_beside_partner(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->partner;

    if ((target->posX - body_b->posX) / 0x10 < -0x2D0)
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            place_targets(body_b, body_b->targetX / 0x100 + body_b->ofsX - 0x1E,
                          body_b->targetY / 0x100 + body_b->ofsY, 0, -1);
            {
                u16 height = 0x28;
                hero_b->body.height = height;
            }
            set_motion_offsets(body_b, 0x600);
        }
        body_b->place = 1;
    }
    else
    {
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            place_targets(body_b, target->targetX / 0x100 + target->ofsX,
                          target->targetY / 0x100 + target->ofsY,
                          target->targetZ / 0x100 + target->ofsZ, -1);
            {
                u16 height = 0x28;
                hero_b->body.height = height;
            }
            set_motion_offsets(body_b, 0x600);
        }
        body_b->place = 0;
    }
    body->state = hero_b_join_partner;
}

/*
 * Hero B's state while it moves at its target (body->partner), set up by
 * hero_b_place_beside_partner. Once B's motion is done (flag 0x20): if the target was out of reach
 * (place != 0), effect 0x2FF9 and a retry (when this body stands on the field); otherwise B hits:
 * resolve_contact_action applies the attack, a target that survives (hp left, or flags111 bit 1)
 * gets effect 0x6E3, and B bounces off (action 0x2005, mirrored) into hero_b_set_fall_timers.
 */
void hero_b_join_partner(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *target = body->partner;
    struct HeroData *targetData;
    u32 result;

    step_motion(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        if (body_b->place != 0)
        {
            effect_spawn_at(0x2FF9, body_b->posX / 0x100, body_b->posY / 0x100, body_b->posZ / 0x100, body_b);
            set_slot_value(0x30, -1);
            if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
            {
                body->state = hero_b_place_beside_partner;
            }
        }
        else
        {
            set_slot_value(0x63, -1);
            ((struct HeroCcBits *)&hero_b->body.cc)->low = 0;
            body_b->scale = 0x100;
            result = resolve_contact_action(body_b, target, 0, 0, 0x040210A8);
            body_b->count = body_b->count + 1;
            if (result == 1)
            {
                obj_slot_update(body_b);
            }
            else
            {
                targetData = target->data;
                if (targetData->unkF6 > 0 || (targetData->flags111 & 2) != 0)
                {
                    s32 x = target->targetX / 0x100 + target->ofsX;
                    s32 y = target->targetY / 0x100 + target->ofsY;
                    s32 z = target->targetZ / 0x100 + target->ofsZ;
                    effect_spawn_at(0x6E3, x, y, z, target);
                }
                if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
                {
                    sprite_set_action(body_b, 0, 0x2005, 0);
                    ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 1;
                }
                ((struct HeroMirrorBits *)&body_b->sprite->mirror)->flip = 1;
                body->state = hero_b_set_fall_timers;
            }
        }
    }
}

/* Hero B bounces back off its target, set up by hero_b_set_fall_timers (both speeds 4 px):
   each frame its x speed shrinks to 0xDE/0x100 of itself and gravity takes 0.5 px off its upward
   speed. Once it has sunk 4 px below the ground it lands: sound 0x47, height and speeds cleared,
   the motion rate reset (when B stands on the field, mode 2 or 4), and the pair action goes on to
   pair_finish_and_rebuild. */
void hero_b_fall_and_land(struct HeroBody *body)
{
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    s32 slowed;

    slowed = (s16)body_b->unkAE * 0xDE;
    if (slowed < 0)
        slowed += 0xFF;
    body_b->unkAE = slowed >> 8;
    body_b->jitterY -= 0x80;
    body_b->posX += (s16)body_b->unkAE;
    body_b->posZ += (s16)(u16)body_b->jitterY;
    if (body_b->posZ <= -0x400)
    {
        set_slot_value(0x47, -1);
        body_b->unkAE = 0;
        body_b->jitterY = 0;
        body_b->posZ = 0;
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->handle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 8);
            body_b->progress = 0;
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        body->state = pair_finish_and_rebuild;
    }
}

// Last state of the pair action, after hero B has fallen and landed: once B's motion is done
// (flag 0x20), each hero that stands on the field (mode 2 or 4), B first, walks back to its own
// target position, plays the standing action (animation 0x2002 without a pose, else 0x204F)
// facing along its span (mirrored when span.a >= span.b), and leaves the pair action through
// enter_finish_rebuild.
void pair_finish_and_rebuild(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroSprite *sprite;
    struct HeroSpan *span;

    state_stack_advance_progress(body_b);
    if ((hero_b->body.flags & 0x20) != 0)
    {
        body_b->posZ = 0;
        set_slot_value(0x53, -1);

        // Hero B.
        if ((hero_b->body.mode & 6) == 2 || (hero_b->body.mode & 6) == 4)
        {
            place_targets(body_b, body_b->data->targetX / 0x100, body_b->data->targetY / 0x100,
                          body_b->data->targetH / 0x100, -1);
            set_motion_start(body_b, 0x400);
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            if (body_b->data->poseIndex == -1)
                sprite_set_action(body_b, 0, 0x2002, 0);
            else
                sprite_set_action(body_b, 0, 0x204F, 0);
            sprite = body_b->sprite;
            {
                s32 flip = 0;
                span = &body_b->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
        }
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->state = 0;
            enter_finish_rebuild(body_b);
        }

        // Hero A.
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            place_targets(body_a, body_a->data->targetX / 0x100, body_a->data->targetY / 0x100,
                          body_a->data->targetH / 0x100, -1);
            set_motion_start(body_a, 0x400);
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            if (body_a->data->poseIndex == -1)
                sprite_set_action(body_a, 0, 0x2002, 0);
            else
                sprite_set_action(body_a, 0, 0x204F, 0);
            sprite = body_a->sprite;
            {
                s32 flip = 0;
                span = &body_a->span;
                if (span->a >= span->b)
                    flip = 1;
                ((struct HeroMirrorBits *)&sprite->mirror)->flip = flip;
            }
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            body_a->state = 0;
            enter_finish_rebuild(body_a);
        }
    }
}
