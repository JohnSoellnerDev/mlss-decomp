/* Knockback Bros. (gLuigiBrosAttacks[3]): Luigi hammers Mario flat (B), bats him at the target (B), and Mario
 * kicks himself off it (A). A while Mario is flat starts the advanced form, in which Luigi bats him back time
 * and again, in rounds of A and B with ever other windows. Starts in sprite_fx.c; the start of Cyclone Bros.
 * follows, the rest of that is in pair_scan.c. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/jitter_place.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "hero/pair_scan.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_inline.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

void knockback_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->state == 0)
    {
        HERO_START_PATH(luigi, 0x10);
        self->state = knockback_bros_get_ready;
    }
}

void knockback_bros_get_ready(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(luigi, 1, SPRITE_LUIGI_KNOCKBACK);
        HERO_STAND(mario);
        self->state = knockback_bros_raise_hammer;
    }
}

void knockback_bros_raise_hammer(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(luigi, 0xA, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(luigi, 20);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = knockback_bros_hammer_mario;
    }
}

void knockback_bros_hammer_mario(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);

    if (luigi->progress < pressEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, pressStart, 20, mario, luigi, target);
        PRESS_WINDOW(luigi, pressStart, pressEnd, luigi, B_BUTTON, 0, 0x14, 3, 0, -0x28, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, pressEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, knockback_bros_strike)

    if (!luigi->flags.motion.done)
        return;

    HERO_PLAY_ONCE(luigi, 6, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 7);
    self->state = knockback_bros_missed_start;
}

/* Luigi knocks Mario over, then sideways into the target. */
void knockback_bros_missed_start(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7E, -1);
        HERO_PLAY_ONCE(mario, 9, SPRITE_MARIO_KNOCKBACK);
        effect_spawn_at(0, POS_PX(mario), mario);
        self->state = knockback_bros_missed_swing;
    }
}

void knockback_bros_missed_swing(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(luigi, 7, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(luigi, 35);
        self->state = knockback_bros_missed_push;
    }
}

void knockback_bros_missed_push(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7E, -1);
        effect_spawn_at(0, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 0xA, AIM_Y(target), 0, -1);
            path_set_speed(mario, 0x400);
        }
        HERO_PLAY_LOOP(mario, 0xA, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_missed_hit;
    }
}

void knockback_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 x;
    s32 y;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_GROUND);
        /* still has hp, or can't be defeated */
        SPAWN_HIT_EFFECT_AT(0x6E3, target, 4, 0x10);
        HERO_PLAY_ONCE(mario, 0xB, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_missed_recoil;
    }
}

void knockback_bros_missed_recoil(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (mario->baseZ == 0)
        {
            if (ACTOR_ACTIVE(mario))
                mario->state = knockback_bros_missed_return;
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                path_set_end(mario, AIM_X(mario) - 0x3A, AIM_Y(mario), 0, -1);
                SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 8, 0x500);
            }
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = knockback_bros_missed_fall;
        }
    }
}

void knockback_bros_missed_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (arc_mark_reached(mario) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (mario->flags.motion.done)
    {
        HERO_PLAY_ONCE(mario, HERO_LAND, SPRITE_MARIO);
        effect_spawn_at(0x33, POS_PX(mario), mario);
        self->state = knockback_bros_missed_land;
    }
}

void knockback_bros_missed_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void knockback_bros_strike(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    HERO_PLAY_ONCE(luigi, 2, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 2);
    self->state = knockback_bros_strike_wait;
}

void knockback_bros_strike_wait(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7C, -1);
        HERO_START_PATH(mario, 0x18);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_bros_flatten;
    }
}

/* Mario shrinks flat; meanwhile A starts the advanced form. */
void knockback_bros_flatten(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 pressStart;
    s32 full;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    pressStart = 0;
    full = PATH_END;
    path_advance_flagged(mario);
    mario->sprite->scaleY = 0x110 - mario->progress / 0x40;

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        if (mario->progress < end)
        {
            mario->flags.bits.absTarget = 0;
        }

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (gWorld->mode.bits.advance != ADVANCE_NONE && step_reached(mario, 0))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_20(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                bros_dim_background(0x4C, 0xC);
            }

            PRESS_WINDOW_ADVANCE(mario, pressStart, full, 0x18, 0, 0x16, 0, mario, luigi, target);

            if (TIMING_RESULT(mario) == TIMING_PENDING)
            {
                PRESS_MISSED(mario, end, mario, A_BUTTON, 0x16, 0, mario, luigi, target);
            }
        }
        ON_GOOD_PRESS(mario, pressStart, full, knockback_adv_start)
    }
    if (!mario->flags.motion.done)
        return;
    mario->sprite->scaleY = 0x100;
    HERO_PLAY_ONCE(mario, 2, SPRITE_MARIO_KNOCKBACK);
    HERO_PLAY_ONCE(luigi, 0xC, SPRITE_LUIGI_KNOCKBACK);
    self->state = knockback_bros_draw_back;
}

void knockback_bros_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(luigi, 0xB, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(mario, 0xA);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_bros_bat;
    }
}

void knockback_bros_bat(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_advance_flagged(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 8;
    pressEnd += perFrame * 2;

    if (mario->progress < pressEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, luigi, B_BUTTON, 0x14, 0, 1, 0, -0x28, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_bros_shoot)

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7D, -1);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 0x15, -1);
        JUMP_ON_TOP(mario, target, 0x19, -5, 0x600);
    }
    HERO_PLAY_LOOP(mario, 4, SPRITE_MARIO_KNOCKBACK);
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = knockback_bros_weak_fly;
}

void knockback_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x6E3, target, 4, 0x10);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 0x10);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x20, 0x400);
        }
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_weak_land;
    }
}

void knockback_bros_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 8, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_weak_return;
    }
}

void knockback_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void knockback_adv_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->sprite->scaleY = 0x100;
    HERO_PLAY_ONCE(mario, 3, SPRITE_MARIO_KNOCKBACK);
    HERO_PLAY_ONCE(luigi, 0xC, SPRITE_LUIGI_KNOCKBACK);
    self->state = knockback_adv_draw_back;
}

void knockback_adv_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(luigi, 0xB, SPRITE_LUIGI_KNOCKBACK);
        HERO_START_PATH(mario, 0xA);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_adv_bat;
    }
}

void knockback_adv_bat(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_advance_flagged(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 8;
    pressEnd += perFrame * 2;

    if (mario->progress < pressEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 1, 0, -0x28, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_shoot)

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7D, -1);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 0x15, -1);
        path_set_speed(mario, 0x600);
    }
    HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
    self->state = knockback_adv_weak_hit;
}

void knockback_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x6F7, target, 6, 0x14);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 0x10);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x20, 0x400);
        }
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_weak_land;
    }
}

void knockback_adv_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 8, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_weak_return;
    }
}

void knockback_adv_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

/* PICK_NEXT_WINDOW as it is compiled here */
#define PICK_NEXT_KNOCKBACK(mario, startField, known, first, range) \
    {                                                               \
        s32 round = TIMING_COUNT(mario);                            \
                                                                    \
        if (round < known)                                          \
        {                                                           \
            mario->dy = first[round][0];                            \
            mario->dh = first[0][TIMING_COUNT(mario) * 2 + 1];      \
        }                                                           \
        else                                                        \
            PICK_RANDOM_WINDOW(mario, startField, range)            \
    }

/* Mario's kicks, for PICK_NEXT_KNOCKBACK */
extern const s8 gKnockbackKickFirst[][2];
extern const s8 gKnockbackKickRange[];

void knockback_bros_shoot(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    effect_spawn_at(0x2FE6, POS_PX(mario) + 8, mario);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 0x15, -1);
        JUMP_ON_TOP(mario, target, 0x90, 0xc, 0x600);
    }
    HERO_PLAY_LOOP(mario, 4, SPRITE_MARIO_KNOCKBACK);
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = knockback_bros_fly;
}

/* The press can already come while Mario still unrolls ... */
void knockback_bros_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 full;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    u32 hit;
    s32 link;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    full = PATH_END;
    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0x18, 0, 2, 0x14, -0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    result = TIMING_RESULT(mario);

    if (result != TIMING_PENDING && step_in_window(mario, full, pressEnd))
    {
        if (result > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            link = hit_target(mario, target, hit);
        }
        else
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            link = hit_target(mario, target, hit);
        }
        mario->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            hero_start_return(mario);
            return;
        }
        if (result > TIMING_MISSED)
            effect_spawn_at(0x2E7A, POS_PX(mario), target);
        else
            effect_spawn_at(0x6F7, mario->posX / 0x100 + 4, mario->posY / 0x100, mario->posZ / 0x100 + 0x14,
                            target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_bros_fly_on;
    }
}

/* ... or in the rest of the flight. */
void knockback_bros_fly_on(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    u32 hit;
    s32 linked;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd - perFrame * 6;
    pressEnd += perFrame * 4;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0x18, 0, 2, 0x14, -0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    result = TIMING_RESULT(mario);

    if (result != TIMING_PENDING && step_in_window(mario, pathEnd, pressEnd))
    {
        if (result > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            linked = hit_target(mario, target, hit);
        }
        else
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            linked = hit_target(mario, target, hit);
        }
        mario->count++;
        if (!(hit & HIT_PIERCES) && linked == 1)
        {
            hero_start_return(mario);
            return;
        }
        if (result > TIMING_MISSED)
            effect_spawn_at(0x2E7A, POS_PX(mario), target);
        else
            effect_spawn_at(0x6F7, mario->posX / 0x100 + 4, mario->posY / 0x100, mario->posZ / 0x100 + 0x14,
                            target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (step_reached(mario, PATH_END))
        play_sound(0x55, -1);

    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 0x10);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x20, 0x400);
        }
        self->state = knockback_bros_land;
    }
}

void knockback_bros_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 7, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_return;
    }
}

void knockback_bros_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void knockback_adv_shoot(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    PICK_NEXT_KNOCKBACK(mario, marioPart->body.dy, 4, gKnockbackKickFirst, gKnockbackKickRange);
    effect_spawn_at(0x2FE6, POS_PX(mario) + 8, mario);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 0x15, -1);
        path_set_speed(mario, 0x600);
    }
    HERO_PLAY_LOOP(mario, 4, SPRITE_MARIO_KNOCKBACK);
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = knockback_adv_fly;
}

void knockback_adv_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, 1, 0, 0x14, 2, 0x14, -0x14, mario, luigi, target);
        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, pressEnd, mario, 1, 0x14, -0x14, mario, luigi, target);
        }
    }

    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_adv_fly_on;
    }
}

/* sprite_set_action ids for a hero standing still, without and with a pose. */
/* Most jitter hits hero A repeats (0: no limit), indexed by gWorld's difficulty bits. */
extern const u8 gKnockbackMaxRounds[];
/* Luigi's blows, for PICK_NEXT_KNOCKBACK */
extern const s8 gKnockbackBatFirst[][2];
extern const s8 gKnockbackBatRange[];

void knockback_adv_fly_on(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 x;
    s32 y;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    pathEnd = PATH_END;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0, 0x14, 2, 0x14, -0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (step_reached(mario, PATH_END))
        play_sound(0x55, -1);

    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x70B, target, 6, 0x14);
        HERO_PLAY_ONCE(mario, 6, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_short_recoil;
    }
}

void knockback_adv_short_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 16);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 32, 0x400);
        }
        self->state = knockback_adv_short_land;
    }
}

void knockback_adv_short_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 7, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_short_return;
    }
}

void knockback_adv_short_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

/* Mario kicks himself off the target; picks the window for Luigi's next blow. */
void knockback_adv_kick(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;
    struct ActorPart *part;
    s32 timing;
    s32 round;
    s32 x;
    s32 y;
    s32 tx;
    s32 ty;

    target->part->battleFlags.bits.staysUp = 1;
    timing = mario->u.timing + 1;
    mario->u.timing = timing;
    round = timing & 0xFFF;
    if (round < 5)
    {
        mario->dy = gKnockbackBatFirst[round][0];
        mario->dh = gKnockbackBatFirst[0][TIMING_COUNT(mario) * 2 + 1];
    }
    else
        PICK_RANDOM_WINDOW(mario, marioPart->body.dy, gKnockbackBatRange)
    HIT_TARGET(mario, target,
               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_PIERCES | HIT_REACHES |
                   HIT_POPUP_ON_BODY);
    part = target->part;
    if ((part->hp > 0) || part->battleFlags.bits.staysUp)
    {
        tx = target->baseX;
        if (tx < 0)
        {
            tx += 0xFF;
        }
        x = tx;
        x = (x >> 8) + target->ofsX;
        ty = target->baseY;
        if (ty < 0)
        {
            if (mario)
            {
                ty += 0xFF;
            }
            else
            {
                ty += 0xFF;
            }
        }
        y = (ty >> 8) + target->ofsY;
        effect_spawn_at(0x2E93, x, y, 0, target);
    }
    HERO_PLAY_ONCE(mario, 6, SPRITE_MARIO_KNOCKBACK);
    self->state = knockback_adv_rebound;
}

/* Back to Luigi, unless these were the most rounds this Bros. level allows (0: no end) */
void knockback_adv_rebound(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 limit;

    if (mario->sprite->flags.bits.animDone)
    {
        limit = gKnockbackMaxRounds[gWorld->turnFlags.bits.brosLevel];
        if (limit != 0 && limit <= TIMING_COUNT(mario))
        {
            if (ACTOR_ACTIVE(self))
                self->state = knockback_adv_finish;
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                AIM_NEAR_HOME(mario, 9, 0x10);
                SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x20, 0x400);
            }
            HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = knockback_adv_bat_back;
        }
    }
}

void knockback_adv_bat_back(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 oldMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(mario);
    oldMode = TIMING_RESULT(mario) & 0xF;
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 20;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    pathEnd = PATH_END;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if ((TIMING_RESULT(mario) & 0xF) == 0)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);

        PRESS_WINDOW(mario, pressStart, pressEnd, luigi, B_BUTTON, 0x18, -0x18, 2, 0, -0x28, mario, luigi,
                     target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, pressEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
        }
    }
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_shoot_again)

    if (TIMING_RESULT(mario) == TIMING_MISSED && TIMING_RESULT(mario) != oldMode &&
        mario->progress < pressEnd && ACTOR_ACTIVE(luigi))
    {
        ACTOR_PLAY_ONCE(luigi, 8, SPRITE_LUIGI_KNOCKBACK);
    }

    if (mario->flags.motion.done)
    {
        play_sound(0x59, -1);
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 7, SPRITE_MARIO_KNOCKBACK);
        HERO_START_PATH(luigi, 0x2F);
        self->state = knockback_adv_drop_return;
    }
}

void knockback_adv_drop_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void knockback_adv_shoot_again(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    PICK_NEXT_KNOCKBACK(mario, marioPart->body.dy, 4, gKnockbackKickFirst, gKnockbackKickRange);
    effect_spawn_at(0x2FE6, mario->posX / 0x100 - 4, mario->posY / 0x100, mario->posZ / 0x100, mario);
    HERO_PLAY_ONCE(luigi, 4, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 4);
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = knockback_adv_shoot_wait;
}

void knockback_adv_shoot_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(mario);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 10, AIM_Y(target) + 3, AIM_Z(target) - 21, -1);
            path_set_speed(mario, 0x600);
        }
        HERO_PLAY_LOOP(mario, 4, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_adv_fly_again;
    }
}

void knockback_adv_fly_again(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 12;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0, 0x14, 2, 0x14, -0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = knockback_adv_fly_on_again;
    }
}

void knockback_adv_fly_on_again(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 fxX;
    s32 fxY;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 12;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0, 0x14, 2, 0x14, -0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, knockback_adv_kick)

    if (mario->flags.motion.done)
    {
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_PIERCES | HIT_REACHES |
                       HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x70B, target, 4, 0x18);
        self->state = knockback_adv_finish;
    }
}

void knockback_adv_finish_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        if (ACTOR_ACTIVE(mario))
        {
            AIM_NEAR_HOME(mario, 9, 0x10);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 0x20, 0x400);
        }
        self->state = knockback_adv_finish_land;
    }
}

void knockback_adv_finish_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 7, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_adv_finish_return;
    }
}

void knockback_adv_finish_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void knockback_adv_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    target->part->battleFlags.bits.staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);
    HERO_PLAY_ONCE(mario, 6, SPRITE_MARIO_KNOCKBACK);
    self->state = knockback_adv_finish_recoil;
}

void knockback_adv_draw_back(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_PLAY_ONCE(luigi, 3, SPRITE_LUIGI_KNOCKBACK);
        self->state = knockback_adv_swing;
    }
}

void knockback_bros_weak_fly(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 5, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_weak_hit;
    }
}

void knockback_bros_draw_back(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_PLAY_ONCE(luigi, 3, SPRITE_LUIGI_KNOCKBACK);
        self->state = knockback_bros_swing;
    }
}

void knockback_bros_missed_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_ONCE(mario, 8, SPRITE_MARIO_KNOCKBACK);
        self->state = knockback_bros_missed_return;
    }
}

void knockback_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
        self->state = knockback_bros_wait_mario;
}

/* The first state of Cyclone Bros. */
u32 cyclone_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, cyclone_bros_line_up);
    return 1;
}

void cyclone_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_CYCLONE;
    gWorld->mode.bits.advance =
        ((gParty->bros[1].hintHammer >> 1) & 1) + ((gParty->bros[1].advancedHammer >> 1) & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    luigi->drawDepth = mario->drawDepth - 0x10;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, 8, 0x10);
        path_set_speed(mario, 0x200);
    }
    HERO_PLAY_LOOP(mario, 0, SPRITE_MARIO_KNOCKBACK);
    if (ACTOR_ACTIVE(mario))
    {
        mario->state = NULL;
        actor_finish_path(mario);
    }

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, -10, -0x10);
        path_set_speed(luigi, 0x200);
    }
    HERO_PLAY_LOOP(luigi, 0, SPRITE_LUIGI_KNOCKBACK);
    self->state = cyclone_bros_luigi_arrive;
}
