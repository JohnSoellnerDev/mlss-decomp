/* Splash Bros. (gMarioBrosAttacks[0]), first part: Mario jumps on Luigi's head and from there high up; Luigi
 * joins him on the B button. The rest is in bros_walk_partner.c. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "hero/bros_timing.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "gfx/model_parts.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

s32 splash_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, splash_bros_line_up);
    return 1;
}

void splash_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_SPLASH;
    gWorld->mode.bits.advance = (gParty->bros[0].hintJump & 1) + (gParty->bros[0].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, 20, -16);
        path_set_speed(luigi, 0x300);
    }

    HERO_REST_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, -34, 16);
        path_set_speed(mario, 0x400);
    }

    HERO_REST(mario);

    self->state = splash_bros_mario_arrive;
}

void splash_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        HERO_START_PATH(mario, 0x10);
        self->state = splash_bros_wind_up;
    }
}

void splash_bros_wind_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x88, -1);
        HERO_PLAY_ONCE(mario, 0, SPRITE_MARIO_GET_READY);
        HERO_PLAY_ONCE(luigi, 0, SPRITE_LUIGI_SPLASH);
        self->state = splash_bros_leap;
    }
}

void splash_bros_leap(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(luigi) - 12, -1);
            SET_JUMP_ARC(mario, 0x2F, 0x466);
        }
        HERO_PLAY_ONCE(mario, 0xE, SPRITE_MARIO_SPLASH);
        mario->work.press.hits = 0;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_land_on_luigi;
    }
}

/* Mario falls on Luigi's head and squeezes him; A on time takes him high up. */
void splash_bros_land_on_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 slowStart;
    s32 pressStart;
    s32 full;
    s32 perFrame;
    s32 pressEnd;
    s32 result;
    s32 ofs;
    u8 sprFlags;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    full = PATH_END;
    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressStart - perFrame * 8;
    pressStart -= perFrame * 4;
    pressEnd = perFrame * 6 + 0x4000;

    if (mario->progress < pressEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0x18, 0, 3, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    result = TIMING_RESULT(mario);
    if (result != TIMING_PENDING && step_in_window(mario, full, pressEnd) && result == TIMING_HIT)
    {
        if (mario->work.press.hits == 0)
            effect_spawn_at(0x2F7D, POS_PX(mario), mario);
        mario->work.press.hits = 1;
    }

    if (step_reached(mario, slowStart))
        set_cur_flags_both(0x40000000);
    if (step_reached(mario, pressStart))
        set_cur_flags_both(0x40000000);
    if (step_reached(mario, PATH_END))
    {
        play_sound(0x7C, -1);
        sprite_set_action(mario, 1, SPRITE_MARIO_SPLASH, 0);
        sprFlags = mario->sprite->flags.byte;
        mario->sprite->flags.byte = sprFlags | 0x10;
    }

    ofs = luigi->ofsZ - 9;
    if (mario->posZ < mario->baseZ && mario->posZ < luigi->posZ + (ofs << 8))
        luigi->sprite->scaleY = DIV(mario->posZ, ofs);

    if (mario->flags.motion.done)
        self->state = splash_bros_spring;
}

/* Luigi stretches again. Without the press Mario only gets a low jump onto the target out of it. */
void splash_bros_spring(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->scaleY <= 255)
    {
        luigi->sprite->scaleY += 0x10;
        if (luigi->sprite->scaleY <= 255)
            return;
        luigi->sprite->scaleY = 0x100;
    }
    luigi->sprite->scaleY = 0x100;
    if (mario->work.press.hits == 1)
    {
        if (ACTOR_ACTIVE(mario))
            mario->state = splash_bros_soar;
        return;
    }
    mario->sprite->flags.bits.hold = 0;
    mario->sprite->animSpeed = 8;
    mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(target), -1);
        JUMP_ON_TOP(mario, target, 0xE10, 0x3C, 0x566);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = splash_bros_low_drop;
}

void splash_bros_low_drop(struct Actor *self)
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
    pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 30, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              0, 1, 0x6E3, 0x2E10);

    if (step_reached(mario, PATH_END))
    {
        play_sound(0x63, -1);
        HERO_PLAY_LOOP(mario, 2, SPRITE_MARIO_SPLASH);
    }

    if (mario->flags.motion.done)
        self->state = splash_bros_low_return;
}

void splash_bros_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(luigi, 0x300);
        play_sound(0x2B, -1);
        HERO_JUMP_HOME(mario);
    }
}

void splash_bros_soar(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
    {
        luigi->state = splash_bros_luigi_walk;
    }
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
        mario->arcHeight = mario->baseZ / 0x100 + 0x32;
        path_set_jump_speed(mario, 0x800);
    }
    HERO_PLAY_LOOP(mario, 3, SPRITE_MARIO_SPLASH);
    self->state = splash_bros_reach_top;
}

void splash_bros_reach_top(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (arc_mark_reached(mario))
    {
        play_sound(0x62, -1); /* plays sound 0x62 */
        HERO_START_PATH(mario, 12);
        self->state = splash_bros_glide;
    }
}

void splash_bros_glide(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 z;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            z = mario->posZ / 0x100;
            path_set_end(mario, AIM_X(target), AIM_Y(target), z, -1);
            SET_JUMP_ARC(mario, 0x28, 0x533);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_over_target;
    }
}

/* Mario floats over to the target. B brings Luigi up to him, A (once the advanced form is known) takes Mario
 * back to Luigi, without a press he drops alone. */
void splash_bros_over_target(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);
    pressEnd = DIV(mario->ground << 14, mario->dhStep);
    perFrame = mario->motionStart;
    slowStart = pressEnd - (((perFrame * 2 + perFrame) << 2) + perFrame);
    pressStart = pressEnd - perFrame * 10;
    goOnFrom = pressStart;
    pressEnd += perFrame * 8;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 30, mario, luigi, target);

        PRESS_WINDOW_FORK(mario, pressStart, pressEnd, 0, -0x24, 0, -0x24, 0x16, 0, 1, 0x16, 0, mario, luigi,
                          target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_FORK_MISSED(mario, pressEnd, 0x16, 0, mario, luigi, target);
        }
    }
    ON_FORKED_PRESS(mario, goOnFrom, pressEnd, splash_bros_luigi_join, splash_adv_turn_back)

    if (step_reached(mario, pressStart))
    {
        set_cur_flags_both(0x40000000);
        luigi->sprite->flags.bits.hold = 0;
    }
    if (step_reached(mario, pressEnd))
        luigi->sprite->flags.bits.hold = 1;

    if (mario->flags.motion.done)
    {
        HERO_START_PATH(mario, 0x10);
        effect_spawn_at(0, POS_PX(mario), mario);
        self->state = splash_bros_solo_dive_start;
    }
}

void splash_bros_solo_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(target), -1);
            path_set_accel(mario, 0, 0xC0);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_solo_dive;
    }
}

void splash_bros_solo_dive(struct Actor *self)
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
    path_accel_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;

    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 40, mario, luigi, target);
        PRESS_WINDOW(mario, pressStart, pressEnd, mario, A_BUTTON, -0x14, 0x14, 1, -0x2A, 0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, pressEnd, mario, A_BUTTON, -0x2A, 0x14, mario, luigi, target);
    }
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              2, 3, 0x6F7, 0x2E29);

    if (step_reached(mario, PATH_END))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(mario, 4, SPRITE_MARIO_SPLASH);
    }

    if (mario->flags.motion.done)
        self->state = splash_bros_solo_return;
}

void splash_bros_solo_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(luigi, 0x300);
        play_sound(0x2B, -1);
        HERO_JUMP_HOME(mario);
    }
}

/* Meanwhile Luigi walks towards the target; he stops half way (splash_bros_luigi_stop). */
void splash_bros_luigi_walk(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(target), AIM_Y(target), 0, -1);
        path_set_speed(luigi, 0x200);
    }
    HERO_REST(luigi);
    self->state = splash_bros_luigi_stop;
}
