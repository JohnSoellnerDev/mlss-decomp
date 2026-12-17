#include "global.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_node.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "actor/actor_candidates.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_node_carry.h"
#include "hero/bros_pair_meet.h"
#include "system/agb_main.h"

/* Bits 1-2 of HeroBody.mode are 1 or 2: the body is drawn, so its sprite can be animated. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit 5: the body's motion has reached its target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroBody.rate that takes progress from 0 to 0x4000 in `frames` frames. */
#define HERO_RATE_FRAMES(frames) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames)

extern struct World *gWorld;
extern u8 *gParty;

u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

/* Hero B state (after hero_b_show_anim_5): once its animation has finished (sprite flags bit 3),
 * switches it back to action 0, unmirrored, in sprite mode 0, starts a 2-frame progress step
 * and hands over to hero_pair_place_b_then_a. */
void hero_b_sprite_step_2(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroBody = &hero->body;

    if ((heroBody->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero->body.mode))
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0xFFFFFFFF, 0);
            ((struct HeroMirrorBits *)&heroBody->sprite->mirror)->flip = 0;
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 0;
        }
        if (HERO_MODE_ACTIVE(heroBody->mode))
        {
            heroBody->handle = HERO_RATE_FRAMES(2);
            heroBody->progress = 0;
            ((struct HeroFlagBits *)&heroBody->flags)->active = 0;
        }
        body->state = hero_pair_place_b_then_a;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished (flag 0x20), for hero B and
 * then hero A (each only in mode 2 or 4), sends the hero to its data's target position (8.8 fixed
 * point, speed 0x400), sets the standing action (0x2002, or 0x204F when it has a pose), faces it
 * along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_b_then_a(struct HeroBody *body)
{
    struct World *world = gWorld;
    struct HeroBody *bodyA = &world->slots[HERO_SLOT_A]->body;
    struct Hero *heroB = world->slots[HERO_SLOT_B];
    struct HeroBody *bodyB = &heroB->body;
    struct HeroData *data;
    u8 *mode;
    struct HeroSprite *sprite;
    s16 *span;
    s32 mirror;
    s32 x;
    s32 y;
    s32 h;
    s32 fixed;

    state_stack_advance_progress((struct Actor *)bodyB);
    if ((bodyB->flags & 0x20) != 0)
    {
        /* hero B */
        if ((heroB->body.mode & 6) == 2 || (heroB->body.mode & 6) == 4)
        {
            data = bodyB->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyB, x, y, h, -1);
            set_motion_start((struct Actor *)bodyB, 0x400);
        }
        if ((bodyB->mode & 6) == 2 || (bodyB->mode & 6) == 4)
        {
            if (bodyB->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyB, 0, 0x204F, 0);
            sprite = bodyB->sprite;
            mirror = 0;
            span = &bodyB->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyB->sprite->flags)->mode = 0;
        }
        mode = &bodyB->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyB->state = 0;
            enter_finish_rebuild((struct Actor *)bodyB);
        }

        /* hero A */
        if ((bodyA->mode & 6) == 2 || (bodyA->mode & 6) == 4)
        {
            data = bodyA->data;
            fixed = data->targetX;
            if (fixed < 0)
                fixed += 0xFF;
            x = fixed >> 8;
            fixed = data->targetY;
            if (fixed < 0)
                fixed += 0xFF;
            y = fixed >> 8;
            fixed = data->targetH;
            if (fixed < 0)
                fixed += 0xFF;
            h = fixed >> 8;
            place_targets((struct Actor *)bodyA, x, y, h, -1);
            set_motion_start((struct Actor *)bodyA, 0x400);
        }
        mode = &bodyA->mode;
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            if (bodyA->data->poseIndex == -1)
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x2002, 0);
            else
                sprite_set_action((struct SpriteObj *)bodyA, 0, 0x204F, 0);
            sprite = bodyA->sprite;
            mirror = 0;
            span = &bodyA->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
            ((struct HeroSpriteBits *)&bodyA->sprite->flags)->mode = 0;
        }
        if ((*mode & 6) == 2 || (*mode & 6) == 4)
        {
            bodyA->state = 0;
            enter_finish_rebuild((struct Actor *)bodyA);
        }
    }
}

/* Advances hero B's motion. Once it is active (flags bit 5), a hero in mode 2 or 4 switches to
   the show animation (action 5, art 0x2053) with its sprite in mode 1, then the body moves on to
   hero_b_sprite_step_2. */
void hero_b_show_anim_5(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroBody = &hero->body;

    state_stack_advance_progress((struct Actor *)heroBody);
    if ((heroBody->flags & 0x20) != 0)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 5, 0x2053, 0);
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
        }
        body->state = hero_b_sprite_step_2;
    }
}

/* Advances hero B's state stack. Once its motion has finished (flag 0x20), if its mode is 2 or 4 (held or
 * stopped) it shows animation 0x2053 from action 0 and sets the sprite mode to 1, then moves on to
 * hero_b_begin_step_sprite. */
void hero_b_show_anim_0(struct HeroBody *body)
{
    struct Hero *hero = gWorld->slots[HERO_SLOT_B];
    struct HeroBody *heroBody = &hero->body;

    state_stack_advance_progress((struct Actor *)heroBody);
    if ((heroBody->flags & 0x20) != 0)
    {
        if ((heroBody->mode & 6) == 2 || (heroBody->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)heroBody, 0, 0x2053, 0);
            ((struct HeroSpriteBits *)&heroBody->sprite->flags)->mode = 1;
        }
        body->state = hero_b_begin_step_sprite;
    }
}
