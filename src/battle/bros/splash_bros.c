/* Splash Bros. (gMarioBrosAttacks[0]): Mario jumps on Luigi's head and from there high up; Luigi joins him on
 * the B button, and both drop on the target. In the advanced form Mario bounces off Luigi a second time. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/splash_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* ==========================================================================
 * The normal form
 * ========================================================================== */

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
    gWorld->mode.advance =
        (gParty->bros[PARTY_MARIO].hintJump & 1) + (gParty->bros[PARTY_MARIO].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, 20, -16);
        path_set_speed(luigi, FIXED(3));
    }

    HERO_WALK_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, -34, 16);
        path_set_speed(mario, FIXED(4));
    }

    HERO_WALK(mario);

    self->state = splash_bros_mario_arrive;
}

void splash_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        HERO_START_PATH(mario, 16);
        self->state = splash_bros_wind_up;
    }
}

void splash_bros_wind_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_WIND_UP, -1);
        HERO_PLAY_ONCE(mario, ONLY_ACTION, SPRITE_MARIO_GET_READY);
        HERO_PLAY_ONCE(luigi, LUIGI_SPLASH_BEND, SPRITE_LUIGI_SPLASH);
        self->state = splash_bros_leap;
    }
}

void splash_bros_leap(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(luigi) - 12, -1);
            SET_JUMP_ARC(mario, 47, FIXED(4.4));
        }

        HERO_PLAY_ONCE(mario, MARIO_SPLASH_LEAP, SPRITE_MARIO_SPLASH);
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
    s32 pathEnd;
    s32 perFrame;
    s32 pressEnd;
    s32 ofs;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressStart - perFrame * 8;
    pressStart -= perFrame * 4;
    pressEnd = pathEnd + perFrame * 6;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 24, 0, WORD_OK, 46, 0, mario,
                luigi, target);

    {
        s32 result = TIMING_RESULT(mario);

        if (GOOD_PRESS_IN(result, mario, pathEnd, pressEnd))
        {
            if (mario->work.press.hits == 0)
                effect_spawn_at(EFFECT_ON_BRO, POS_PX(mario), mario);
            mario->work.press.hits = 1;
        }
    }

    if (step_reached(mario, slowStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (step_reached(mario, pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (step_reached(mario, PATH_END))
    {
        play_sound(SE_SOFT_LANDING, -1);
        PLAY_SPRITE(mario, MARIO_SPLASH_VAULT, SPRITE_MARIO_SPLASH);
        mario->sprite->flags.hold = 1;
    }

    ofs = luigi->ofsZ - 9;
    if (mario->posZ < mario->baseZ && mario->posZ < luigi->posZ + PIXELS(ofs))
        luigi->sprite->scaleY = DIV(mario->posZ, ofs);

    if (mario->flags.arrived)
        self->state = splash_bros_spring;
}

/* Luigi stretches again. Without the press Mario only gets a low jump onto the target out of it. */
void splash_bros_spring(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->scaleY < FIXED(1))
    {
        luigi->sprite->scaleY += FIXED(0.0625);
        if (luigi->sprite->scaleY < FIXED(1))
            return;
        luigi->sprite->scaleY = FIXED(1);
    }

    luigi->sprite->scaleY = FIXED(1);

    if (mario->work.press.hits == 1)
    {
        if (ACTOR_ACTIVE(mario))
            mario->state = splash_bros_soar;
        return;
    }

    mario->sprite->flags.hold = 0;
    mario->sprite->animSpeed = ANIM_SPEED(0.5);
    mario->sprite->flags.mode = ANIM_HOLD_LAST;
    play_sound(SE_BRO_JUMP, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(target), -1);
        JUMP_ON_TOP(mario, target, 60, FIXED(5.4));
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

    TIMED_PRESS(mario, slowStart, 30, pressStart, pressEnd, mario, A_BUTTON, 24, 0, WORD_GOOD, -42, 0, mario,
                luigi, target);
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              0, 1, EFFECT_WEAK_HIT, EFFECT_GOOD_HIT);

    if (step_reached(mario, PATH_END))
    {
        play_sound(SE_HIT, -1);
        HERO_PLAY_LOOP(mario, MARIO_SPLASH_SIT_DROP, SPRITE_MARIO_SPLASH);
    }

    if (mario->flags.arrived)
        self->state = splash_bros_low_return;
}

void splash_bros_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(luigi, FIXED(3));
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_HOME(mario);
    }
}

void splash_bros_soar(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
        luigi->state = splash_bros_luigi_walk;

    play_sound(SE_BRO_JUMP, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
        mario->arcHeight = TO_PIXELS(mario->baseZ) + 50;
        path_set_jump_speed(mario, FIXED(8));
    }

    HERO_PLAY_LOOP(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH);
    self->state = splash_bros_reach_top;
}

void splash_bros_reach_top(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (arc_top_reached(mario))
    {
        play_sound(SE_LIFT_OFF, -1);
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
    if (mario->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
        {
            z = TO_PIXELS(mario->posZ);
            path_set_end(mario, AIM_X(target), AIM_Y(target), z, -1);
            SET_JUMP_ARC(mario, 40, FIXED(5.2));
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
    pressEnd = DIV(mario->arcBend << 14, mario->dhStep);
    perFrame = mario->motionStart;
    slowStart = pressEnd - (((perFrame * 2 + perFrame) << 2) + perFrame);
    pressStart = pressEnd - perFrame * 10;
    goOnFrom = pressStart;
    pressEnd += perFrame * 8;

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, slowStart, 30, mario, luigi, target);

        PRESS_WINDOW_FORK(mario, pressStart, pressEnd, 0, -36, 0, -36, 22, 0, WORD_GOOD, 22, 0, mario, luigi,
                          target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_FORK_MISSED(mario, pressEnd, 22, 0, mario, luigi, target);
        }
    }

    ON_FORKED_PRESS(mario, goOnFrom, pressEnd, splash_bros_luigi_join, splash_adv_turn_back)

    if (step_reached(mario, pressStart))
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        luigi->sprite->flags.hold = 0;
    }

    if (step_reached(mario, pressEnd))
        luigi->sprite->flags.hold = 1;

    if (mario->flags.arrived)
    {
        HERO_START_PATH(mario, 16);
        effect_spawn_at(EFFECT_NONE, POS_PX(mario), mario);
        self->state = splash_bros_solo_dive_start;
    }
}

void splash_bros_solo_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(target), -1);
            path_set_accel(mario, 0, FIXED(0.75));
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

    TIMED_PRESS(mario, slowStart, 40, pressStart, pressEnd, mario, A_BUTTON, -20, 20, WORD_GOOD, -42, 20,
                mario, luigi, target);
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              2, 3, EFFECT_WEAK_HIT_2, EFFECT_GOOD_HIT_2);

    if (step_reached(mario, PATH_END))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY_LOOP(mario, MARIO_SPLASH_SPREAD, SPRITE_MARIO_SPLASH);
    }

    if (mario->flags.arrived)
        self->state = splash_bros_solo_return;
}

void splash_bros_solo_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_RETURN_HOME(luigi, FIXED(3));
        play_sound(SE_BRO_JUMP, -1);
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
        path_set_speed(luigi, FIXED(2));
    }

    HERO_WALK(luigi);
    self->state = splash_bros_luigi_stop;
}

/* Luigi hangs 30 px below Mario. */
void splash_bros_pair_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ - PIXELS(30);

    if (mario->flags.arrived)
    {
        play_sound(SE_HEAVE, -1);
        PUT_AT_ACTOR(luigi, mario);
        HERO_PLAY_ONCE(mario, MARIO_SPLASH_WHEEL, SPRITE_MARIO_SPLASH);
        HERO_PLAY_ONCE(luigi, LUIGI_SPLASH_WHEEL, SPRITE_LUIGI_SPLASH);
        effect_spawn_at(EFFECT_PAIR_WHEEL, POS_PX(mario) + 23, mario);

        self->state = splash_bros_pair_dive_start;
    }
}

void splash_bros_pair_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(target), -1);
            path_set_accel(mario, 0, FIXED(0.75));
        }

        HERO_PLAY_ONCE(mario, MARIO_SPLASH_TURN_DOWN, SPRITE_MARIO_SPLASH);
        HERO_PLAY_ONCE(luigi, LUIGI_SPLASH_TURN_DOWN, SPRITE_LUIGI_SPLASH);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_pair_dive;
    }
}

void splash_bros_pair_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 pressStart;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pathEnd = PATH_END;
    pressStart = PATH_END;

    path_accel_step(mario);
    gWorld->brosFlags.bothReturn = 1;
    perFrame = mario->motionStart;
    slowStart = pressStart + perFrame * -7;
    pressStart += perFrame * -5;
    pressEnd = pathEnd + perFrame * 7;

    TIMED_PRESS(mario, slowStart, 50, pressStart, pressEnd, mario, A_BUTTON, -20, 20, WORD_GREAT, -42, 20,
                mario, luigi, target);
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              4, 5, EFFECT_WEAK_HIT_3, EFFECT_GOOD_HIT_3);

    PUT_AT_ACTOR(luigi, mario);
    gWorld->brosFlags.bothReturn = 0;

    if (step_reached(mario, pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);

    if (step_reached(mario, PATH_END))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY_LOOP(mario, MARIO_SPLASH_DIVE, SPRITE_MARIO_SPLASH);
        HERO_PLAY_LOOP(luigi, LUIGI_SPLASH_DIVE, SPRITE_LUIGI_SPLASH);
    }

    if (mario->flags.arrived)
        self->state = splash_bros_pair_return;
}

void splash_bros_pair_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_JUMP_HOME(luigi);
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_HOME(mario);
    }
}

void splash_bros_luigi_leap(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), TO_PIXELS(mario->baseZ) - 30, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(mario->baseZ) + 20, FIXED(8));
        }

        HERO_ACT_ONCE(luigi, HERO_JUMP);
        self->state = splash_bros_luigi_catch;
    }
}

void splash_bros_luigi_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *spriteA;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        effect_spawn_at(EFFECT_ON_BRO, POS_PX(mario), mario);
        play_sound(SE_SPIN_UP, -1);
        HERO_START_PATH(luigi, 20);
        spriteA = mario->sprite;
        PLAY_SPRITE_FROM(luigi, LUIGI_SPLASH_SPIN_UP, SPRITE_LUIGI_SPLASH, spriteA->frame);
        PLAY_SPRITE_FROM(mario, spriteA->anim, SPRITE_ID(spriteA), spriteA->frame);

        self->state = splash_bros_pair_hang;
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

/* Mario flies on until he is over Luigi, or back the way he came when Luigi is behind him. */
void splash_adv_turn_back(struct Actor *self)
{
    struct Actor *mario;

    struct Actor *luigi;

    gWorld->mode.advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->baseX < mario->baseX)
    {
        u16 *progress = &mario->progress;

        *progress -= (mario->motionStart * mario->motionSpeed) / 128;
    }

    path_step(mario);
    if ((mario->posX - luigi->baseX) * (mario->baseX - luigi->baseX) <= 0)
    {
        mario->posX = luigi->baseX;
        mario->posY = luigi->baseY;
        HERO_PLAY_ONCE(mario, MARIO_SPLASH_TURN_BACK, SPRITE_MARIO_SPLASH);
        HERO_START_PATH(mario, 8);

        self->state = splash_adv_drop_start;
    }
}

void splash_adv_drop_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(luigi) - 8, -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(3));
        }

        HERO_PLAY_ONCE(luigi, LUIGI_SPLASH_CATCH, SPRITE_LUIGI_SPLASH);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_adv_land_on_luigi;
    }
}

/* Luigi has to throw Mario back up with B. */
void splash_adv_land_on_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 zLimit;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);

    zLimit = luigi->ofsZ - 12;
    if (TO_PIXELS(mario->posZ) < zLimit)
    {
        if (luigi->sprite->scaleY == FIXED(1))
            play_sound(SE_SOFT_LANDING, -1);
        luigi->sprite->scaleY = DIV(mario->posZ, zLimit);
    }

    perFrame = mario->motionStart;
    slowStart = -(perFrame << 3) + PATH_END;
    goOnFrom = PATH_END - perFrame * 6;
    pressStart = goOnFrom;
    pressEnd = perFrame * 4 + PATH_END;
    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GOOD, 46, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(mario, goOnFrom, pressEnd, splash_adv_launch)

    if (!mario->flags.arrived)
        return;

    play_sound(SE_HOP, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 8, AIM_Y(target), AIM_Z(target) - 8, -1);
        JUMP_ON_TOP(mario, target, 64, FIXED(6));
    }

    HERO_PLAY_LOOP(mario, HERO_FLIP, SPRITE_MARIO);
    HERO_PLAY_ONCE(luigi, LUIGI_SPLASH_TOSS, SPRITE_LUIGI_SPLASH);
    self->state = splash_adv_low_hit;
}

void splash_adv_low_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    path_step(mario);
    SPRING_BACK(luigi, 16);

    if (mario->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HERO_PLAY_ONCE(mario, MARIO_SPLASH_FLAIL, SPRITE_MARIO_SPLASH);
        HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);
        SET_HIT_STATUS(mario, 0, FIXED(1));
        result = bro_attack_hit(mario, target, 0, 0,
                                HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;

        if (result == ATTACK_ON_SPIKES)
        {
            hero_start_return(mario);
            return;
        }

        SPAWN_HIT_EFFECT(EFFECT_WEAK_HIT_3, target);
        HERO_START_PATH(mario, 8);
        self->state = splash_adv_low_bounce;
    }
}

void splash_adv_low_bounce(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HOP, -1);

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 60, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 40, FIXED(5));
        }

        HERO_PLAY_LOOP(mario, HERO_FLIP_OFF, SPRITE_MARIO);
        self->state = splash_adv_low_land;
    }
}

void splash_adv_low_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK);
        mario->sprite->oam.flipX = 1;

        self->state = splash_adv_low_return;
    }
}

void splash_adv_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void splash_adv_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(SE_LIFT_OFF, -1);
    effect_spawn_at(EFFECT_TOSS, POS_PX(mario), mario);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(target) + 60, -1);
        JUMP_ON_TOP(mario, target, 64, FIXED(6));
    }

    HERO_PLAY_LOOP(mario, MARIO_SPLASH_SPIN_FAST, SPRITE_MARIO_SPLASH);
    HERO_PLAY_ONCE(luigi, LUIGI_SPLASH_TOSS, SPRITE_LUIGI_SPLASH);
    self->state = splash_adv_rise;
}

void splash_adv_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    SPRING_BACK(luigi, 16);

    if (mario->flags.arrived)
    {
        HERO_PLAY_LOOP(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH);
        HERO_START_PATH(mario, 12);
        self->state = splash_adv_dive_start;
    }
}

void splash_adv_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(target) - 4, -1);
            path_set_accel(mario, 0, FIXED(0.8)); /* start speed 0, acceleration 0.8 */
        }

        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_adv_dive;
    }
}

void splash_adv_dive(struct Actor *self)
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
    slowStart = pressEnd - perFrame * 6;
    pressStart = pressEnd - perFrame * 4;
    pressEnd += perFrame * 2;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 24, 0, WORD_GREAT, 46, 0, mario,
                luigi, target);
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY,
              7, 8, EFFECT_WEAK_HIT_3, EFFECT_GOOD_HIT_3);

    if (mario->flags.arrived == 0)
        return;

    effect_spawn_at(EFFECT_BOUNCE, POS_PX(mario), mario);
    HERO_PLAY_LOOP(mario, MARIO_SPLASH_DRILL, SPRITE_MARIO_SPLASH);
    HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);
    self->state = splash_adv_bounce_off;
}

void splash_adv_bounce_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 60, AIM_Y(mario), 0, -1);
            mario->arcHeight = TO_PIXELS(mario->baseZ) + 40; /* the arc's peak */
            path_set_jump_speed(mario, FIXED(5));
        }

        HERO_PLAY_LOOP(mario, MARIO_SPLASH_DRILL_OFF, SPRITE_MARIO_SPLASH);
        self->state = splash_adv_tumble;
    }
}

void splash_adv_tumble(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (step_reached(mario, PATH_END / 3) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_LOOP(mario, MARIO_SPLASH_SPIN_FAST, SPRITE_MARIO_SPLASH);
    }

    /* two thirds */
    if (step_reached(mario, PATH_END * 2 / 3) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_LOOP(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH);
    }

    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK);
        self->state = splash_adv_return;
    }
}

void splash_adv_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* ==========================================================================
 * Short steps of the normal form
 * ========================================================================== */

void splash_bros_pair_hang(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
            mario->state = splash_bros_pair_rise;
        luigi->state = NULL;
    }
}

void splash_bros_luigi_join(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
        luigi->state = splash_bros_luigi_wind_up;
    self->state = splash_bros_idle;
}

void splash_bros_luigi_stop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->progress >= PATH_END / 2)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_SPLASH_BRACE, SPRITE_LUIGI_SPLASH);
        luigi->sprite->flags.hold = 1;
        luigi->state = NULL;
    }
}

void splash_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        HERO_STAND(mario);
        self->state = splash_bros_wait_luigi;
    }
}

void splash_bros_luigi_wind_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_ACT_ONCE(luigi, HERO_WIND_UP);
    self->state = splash_bros_luigi_leap;
}

/* Luigi's states run the attack until he has reached Mario. */
void splash_bros_idle(struct Actor *self)
{
}
