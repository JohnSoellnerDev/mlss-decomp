#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_arrive.h"
#include "hero/pair_regroup.h"
#include "hero/pair_to_partner.h"
#include "hero/place_actions.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "struct/sys.h"
#include "hero/world_mode.h"

extern struct Sys gSys;

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit 3: the current animation has finished. */
#define HERO_SPRITE_ANIM_DONE 8

/* HeroBody.flags bit 5: the body's motion has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

extern struct World *gWorld;
extern u8 *gParty;



/* Where on the jump's arc (in progress units, 0x4000 = landing) the mark at total out of dist is. */
static inline s32 arc_mark(s32 dist, s32 total)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(total << 14, dist);
}

/* step_reached without the clamps, for a mark already in range. */
static inline u32 step_reached_at(struct HeroBody *a, s32 x)
{
    register u32 r asm("r1");
    s32 t;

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

/* Party record flags at +0x44: five 6-bit flag sets from bit 12 of the word; the fourth one
   straddles the two words. */
struct PartyFlags44
{
    u8 filler0[0x44];
    u32 unk44 : 12;
    u32 set0 : 6;
    u32 set1 : 6;
    u32 set2 : 6;
    u32 set3 : 6 __attribute__((packed));
    u32 set4 : 6;
};




/*
 * Once hero B's animation has finished (sound 0x53), sends hero B and then hero A back to
 * their home positions (data->target, in pixels) at speed 0x400, each in its standing pose
 * (0x2002, or 0x204F when it has a pose) facing the way its span says, and leaves both
 * waiting in enter_finish_rebuild for the walk to end.
 */
void hero_pair_finish(struct HeroBody *body)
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

    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    if (bodyB->sprite->flags & HERO_SPRITE_ANIM_DONE)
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
            place_targets((struct Actor *)bodyB, homeX, homeY, homeH, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            if (bodyB->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyB->sprite->mirror)->flip = (span = &bodyB->span.a)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyB->mode))
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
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
            place_targets((struct Actor *)bodyA, homeX, homeY, homeH, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            if (bodyA->data->poseIndex == -1)
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            }
            ((struct HeroMirrorBits *)&bodyA->sprite->mirror)->flip = (span = &bodyA->span.a)[0] >= span[1];
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(bodyA->mode))
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }
    }
}

/* For an active body (HERO_MODE_ACTIVE), sets its targets to its whole-pixel target position plus its sprite
 * offset (the x target 30 px further left), sets its height to the target z plus 40 px and starts its motion
 * offsets at speed 0x600. Then the body moves on to body_step_reset_pose. */
void body_set_target_offset(struct HeroBody *body)
{
    s32 roundX;
    s32 roundY;
    s32 roundZ;
    s32 spotX;
    s32 spotY;

    if (HERO_MODE_ACTIVE(body->mode))
    {
        roundX = body->targetX;
        if (roundX < 0)
        {
            roundX += 0xff;
        }
        spotX = (roundX >> 8) + body->ofsX - 0x1e;
        roundY = body->targetY;
        if (roundY < 0)
        {
            roundY += 0xff;
        }
        spotY = (roundY >> 8) + body->ofsY;
        place_targets((struct Actor *)body, spotX, spotY, 0, -1);
        roundZ = body->targetZ;
        if (roundZ < 0)
        {
            roundZ += 0xff;
        }
        body->height = (roundZ >> 8) + 0x28;
        set_motion_offsets((struct Actor *)body, 0x600);
    }
    body->state = body_step_reset_pose;
}

/* Steps the body's motion each frame. Once its motion has reached the target (HERO_FLAG_MOTION_DONE),
 * releases the sprite from the active list and moves on to hero_pair_end_when_idle. */
void body_step_reset_pose(struct HeroBody *body)
{
    step_motion((struct Actor *)body);
    if ((body->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        obj_detach_active(body->sprite);
        body->state = hero_pair_end_when_idle;
    }
}

/* Starts hero A's 0x2032 animation: sets two top bits of the world mode, then, if hero A's body is
   drawn, starts its action 8 and sets its sprite mode. The body then moves to
   hero_a_anim_2032_sprite, which waits for the animation to finish. */
void hero_a_start_anim_2032(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *bodyA;

    {
        s32 mode = world->mode.byte;

        mode |= 0xC0;
        world->mode.byte = mode;
    }
    bodyA = &gWorld->slots[HERO_SLOT_A]->body;
    if (HERO_MODE_ACTIVE(bodyA->mode))
    {
        sprite_set_action((struct SpriteObj *)bodyA, 8, 0x2032, 0);
        ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 1;
    }
    body->state = hero_a_anim_2032_sprite;
}

/* Sets the body's state to hero_pair_place_b_beside_a, which places hero B beside hero A. */
void hero_b_steps(struct HeroBody *body)
{
    body->state = hero_pair_place_b_beside_a;
}

/* Sets the body's state to hero_b_take_target_pose, which has hero B take its target pose. */
void hero_b_set_take_target_state(struct HeroBody *body)
{
    body->state = hero_b_take_target_pose;
}

/* Sets up hero B's fall: its timer and fall speed (unkB2) both get 0x400, then the body goes on to
 * hero_b_fall_and_land. */
void hero_b_set_fall_timers(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;

    body_b->unkAE = 0x400;
    body_b->jitterY = 0x400;
    body->state = hero_b_fall_and_land;
}

/*
 * Hero A's step while hero B walks in beside its partner. Moves hero B; once its flag 0x20 is
 * set (it has arrived), spawns the landing effect, plays sound 0x30, shifts hero B 0x120 px
 * right of its spot, lands it at the partner's height, and hands hero A to hero_b_place_beside_partner.
 */
void hero_b_enter_side(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *heroB = &world->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;

    step_motion((struct Actor *)heroB);
    if ((heroB->flags & 0x20) != 0)
    {
        effect_spawn_at(0x2FF9, heroB->posX / 0x100, heroB->posY / 0x100, heroB->posZ / 0x100, (struct ActorObj *)heroB);
        set_slot_value(0x30, -1);
        heroB->posX += 0x12000;
        heroB->targetX = heroB->posX;
        heroB->targetY = heroB->posY = partner->posY;
        body->state = hero_b_place_beside_partner;
    }
}

/* Runs while the body waits on hero A: steps hero A's motion, and once its flag 0x20 is set, stops
   its animation if it is in mode 2 or 4 (back to the idle frame, no mirror) and moves on to
   hero_a_step_16_b_idle. */
void hero_a_stop_anim(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *heroA = &world->slots[HERO_SLOT_A]->body;

    step_motion((struct Actor *)heroA);
    if ((heroA->flags & HERO_FLAG_MOTION_DONE) != 0)
    {
        if (HERO_MODE_ACTIVE(heroA->mode))
        {
            sprite_set_action((struct SpriteObj *)heroA, 0, -1, 0);
            ((struct HeroMirrorBits *)&heroA->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&heroA->sprite->flags)->mode = 0;
        }
        body->state = hero_a_step_16_b_idle;
    }
}

/* Waits as the pair's last state. Once neither hero has a state left (both are idle), it frees the
 * slot-4 tiles and releases this body. */
void hero_pair_end_when_idle(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;

    if (body_a->state == 0 && body_b->state == 0)
    {
        release_slot4_tiles();
        obj_release((struct PoolObj *)body);
    }
}

/*
 * State while hero B steps and hero A plays the 0x2032 animation. Once hero A's sprite flag
 * bit 3 is set, the slot value 0x53 is cleared, hero A switches to action 9 with sprite mode 1
 * if its mode field (bits 1-2) is 1 or 2, and the state moves on to hero_a_copy_partner_pos.
 */
void hero_a_anim_2032_sprite(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *body_a = &world->slots[HERO_SLOT_A]->body;
    struct HeroBody *body_b = &world->slots[HERO_SLOT_B]->body;

    step_motion((struct Actor *)body_b);
    if ((body_a->sprite->flags & HERO_SPRITE_ANIM_DONE) != 0)
    {
        set_slot_value(0x53, -1);
        if (HERO_MODE_ACTIVE(body_a->mode))
        {
            sprite_set_action((struct SpriteObj *)body_a, 9, 0x2032, 0);
            ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 1;
        }
        body->state = hero_a_copy_partner_pos;
    }
}
