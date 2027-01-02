/* Splash Bros. (gMarioBrosAttacks[0]): Mario jumps on Luigi's head and from there high up; Luigi joins him on
 * the B button, and both drop on the target. In the advanced form Mario bounces off Luigi a second time. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/splash_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void splash_bros_line_up(Actor *self);
static void splash_bros_mario_arrive(Actor *self);
static void splash_bros_wait_luigi(Actor *self);
static void splash_bros_wind_up(Actor *self);
static void splash_bros_leap(Actor *self);

static void splash_bros_land_on_luigi(Actor *self);
static void splash_bros_spring(Actor *self);
static void splash_bros_low_drop(Actor *self);
static void splash_bros_low_return(Actor *self);
static void splash_bros_soar(Actor *self);
static void splash_bros_reach_top(Actor *self);
static void splash_bros_glide(Actor *self);
static void splash_bros_over_target(Actor *self);

static void splash_bros_solo_dive_start(Actor *self);
static void splash_bros_solo_dive(Actor *self);
static void splash_bros_solo_return(Actor *self);
static void splash_bros_luigi_walk(Actor *self);
static void splash_bros_luigi_stop(Actor *self);
static void splash_bros_luigi_join(Actor *self);
static void splash_bros_idle(Actor *self);
static void splash_bros_luigi_wind_up(Actor *self);

static void splash_bros_pair_dive_start(Actor *self);
static void splash_bros_pair_dive(Actor *self);
static void splash_bros_pair_return(Actor *self);
static void splash_bros_luigi_leap(Actor *self);
static void splash_bros_luigi_catch(Actor *self);
static void splash_bros_pair_hang(Actor *self);

static void splash_adv_turn_back(Actor *self);
static void splash_adv_drop_start(Actor *self);
static void splash_adv_land_on_luigi(Actor *self);
static void splash_adv_low_hit(Actor *self);
static void splash_adv_low_bounce(Actor *self);
static void splash_adv_low_land(Actor *self);
static void splash_adv_low_return(Actor *self);

static void splash_adv_launch(Actor *self);
static void splash_adv_rise(Actor *self);
static void splash_adv_dive_start(Actor *self);
static void splash_adv_dive(Actor *self);
static void splash_adv_bounce_off(Actor *self);
static void splash_adv_tumble(Actor *self);
static void splash_adv_return(Actor *self);

/* ==========================================================================
 * Splash Bros: the start and Mario's leap
 * ========================================================================== */

bool splash_bros_start(Actor *self)
{
    BroStats *stats = hero_stats(self);

    self->part->damageScale = stats->jumpScale;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    luigi->target = target;

    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;

    target->motionSpeed = Q8(1.0);
    luigi->motionSpeed = Q8(1.0);
    mario->motionSpeed = Q8(1.0);
    self->state = splash_bros_line_up;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void splash_bros_line_up(Actor *self)
{
    gWorld->brosMove = BROS_SPLASH;
    gWorld->advance =
        (gParty->bros[PARTY_MARIO].hintJump & 1) + (gParty->bros[PARTY_MARIO].advancedJump & 1) * 2;

    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    HERO_GO_TO(luigi, luigi->part->homeX / ONE_PIXEL + 20, luigi->part->homeY / ONE_PIXEL - 16,
               luigi->part->homeZ / ONE_PIXEL, Q8(3.0));
    HERO_WALK(luigi);
    luigi->walk_to_end();

    HERO_GO_TO(mario, mario->part->homeX / ONE_PIXEL - 34, mario->part->homeY / ONE_PIXEL + 16,
               mario->part->homeZ / ONE_PIXEL, Q8(4.0));
    HERO_WALK(mario);
    self->state = splash_bros_mario_arrive;
}

static void splash_bros_mario_arrive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        HERO_STAND_STILL(mario);
        self->state = splash_bros_wait_luigi;
    }
}

static void splash_bros_wait_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        mario->path_start(16);
        self->state = splash_bros_wind_up;
    }
}

static void splash_bros_wind_up(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_WIND_UP, -1);
        HERO_PLAY(mario, ONLY_ACTION, SPRITE_MARIO_GET_READY, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, LUIGI_SPLASH_BEND, SPRITE_LUIGI_SPLASH, ANIM_HOLD_LAST);
        self->state = splash_bros_leap;
    }
}

static void splash_bros_leap(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_TO(mario, luigi->aim_x(), luigi->aim_y(), luigi->aim_z() - 12, 47, Q8(4.4));
        HERO_PLAY(mario, MARIO_SPLASH_LEAP, SPRITE_MARIO_SPLASH, ANIM_HOLD_LAST);
        mario->work[PRESS_HITS] = 0;
        mario->timing &= 0xFFF;
        self->state = splash_bros_land_on_luigi;
    }
}

/* ==========================================================================
 * Splash Bros: Mario lands on Luigi and springs
 * ========================================================================== */

/* Mario falls on Luigi's head and squeezes him; A on time takes him high up. */
static void splash_bros_land_on_luigi(Actor *self)
{
    s32 slowStart;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressStart = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    slowStart = pressStart + perFrame * -8;
    pressStart += perFrame * -4;
    s32 pressEnd = pathEnd + perFrame * 6;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the A window: from 4 steps before the end to 6 after */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_OK, mario, 46, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result == TIMING_HIT)
    {
        /* the first good press shows the effect on Mario, once */
        if (mario->work[PRESS_HITS] == 0)
            effect_spawn_at(EFFECT_ON_BRO, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, mario);

        mario->work[PRESS_HITS] = 1;
    }

    /* the battle gives its cue at the start of the window */
    if (mario->step_reached(slowStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (mario->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);

    /* Mario lands softly on Luigi's head and is held there */
    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_SOFT_LANDING, -1);
        sprite_set_action(mario, MARIO_SPLASH_VAULT, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->hold = 1;
    }

    s32 ofs = luigi->ofsZ - 9;

    /* Luigi is squashed while Mario comes down on him */
    if (mario->pos.z < mario->baseZ && mario->pos.z < luigi->pos.z + ofs * ONE_PIXEL)
        luigi->sprite->scaleY = DIV(mario->pos.z, ofs);

    /* Mario has arrived: Luigi stretches again */
    if (mario->arrived)
        self->state = splash_bros_spring;
}

/* Luigi stretches again. Without the press Mario only gets a low jump onto the target out of it. */
static void splash_bros_spring(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    /* Luigi's stretch grows by a step each frame until it is full */
    if (luigi->sprite->scaleY < Q8(1.0))
    {
        luigi->sprite->scaleY += Q8(0.0625);
        if (luigi->sprite->scaleY < Q8(1.0))
            return;

        luigi->sprite->scaleY = Q8(1.0);
    }

    luigi->sprite->scaleY = Q8(1.0);

    /* one press landed: Mario soars; without it the low drop follows */
    if (mario->work[PRESS_HITS] == 1)
    {
        if (IN_PLAY(mario))
            mario->state = splash_bros_soar;

        return;
    }

    /* Mario springs off Luigi with a jump over the target */
    mario->sprite->hold = 0;
    mario->sprite->animSpeed = 8;
    mario->sprite->endMode = ANIM_HOLD_LAST;
    play_sound(SE_BRO_JUMP, -1);

    if (IN_PLAY(mario))
    {
        path_set_end(mario, target->aim_x(), target->aim_y(), target->aim_z(), -1);
        mario->jump_over(target, 60);
        path_set_jump_speed(mario, Q8(5.4));
    }

    mario->timing &= 0xFFF;
    self->state = splash_bros_low_drop;
}

/* ==========================================================================
 * Splash Bros: Mario's low drop
 * ========================================================================== */

/* Mario drops low onto the target: a press of A in time makes a good hit, otherwise a weak one. */
static void splash_bros_low_drop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the A window: from 7 steps before the end to 5 after */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the A button shows for Mario */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -42, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press makes the stronger hit */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_LOW_GOOD);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_LOW_WEAK);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->pos.count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);

        mario->timing &= 0xFFF;
        mario->arrived = 1;
    }

    /* Mario lands and sits in the splash */
    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_HIT, -1);
        HERO_PLAY(mario, MARIO_SPLASH_SIT_DROP, SPRITE_MARIO_SPLASH, ANIM_LOOP);
    }

    if (mario->arrived)
        self->state = splash_bros_low_return;
}

static void splash_bros_low_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(luigi, Q8(3.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
        play_sound(SE_BRO_JUMP, -1);

        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 40, Q8(7.8));
        mario->crouch_and_jump();
    }
}

static void splash_bros_soar(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (IN_PLAY(luigi))
        luigi->state = splash_bros_luigi_walk;

    play_sound(SE_BRO_JUMP, -1);
    HERO_JUMP_TO(mario, mario->aim_x(), mario->aim_y(), 0, mario->baseZ / ONE_PIXEL + 50, Q8(8.0));
    HERO_PLAY(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH, ANIM_LOOP);
    self->state = splash_bros_reach_top;
}

static void splash_bros_reach_top(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->step_reached_at(parabola_top(mario->dhStep, mario->ground)))
    {
        play_sound(SE_LIFT_OFF, -1);
        mario->path_start(12);
        self->state = splash_bros_glide;
    }
}

static void splash_bros_glide(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        if (IN_PLAY(mario))
        {
            s32 z = mario->pos.z / ONE_PIXEL;

            path_set_end(mario, target->aim_x(), target->aim_y(), z, -1);
            mario->set_peak(40);
            path_set_jump_speed(mario, Q8(5.2));
        }

        mario->timing &= 0xFFF;
        self->state = splash_bros_over_target;
    }
}

/* ==========================================================================
 * Splash Bros: Mario floats over and Luigi joins
 * ========================================================================== */

/* Mario floats over to the target. B brings Luigi up to him, A (once the advanced form is known) takes Mario
 * back to Luigi, without a press he drops alone. */
static void splash_bros_over_target(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(mario);
    s32 pressEnd = DIV(mario->ground << 14, mario->dhStep);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -13;

    s32 pressStart = pressEnd + perFrame * -10;
    s32 goOnFrom = pressStart;
    pressEnd += perFrame * 8;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* the slow motion starts 13 steps before the end */
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with
         * the advanced one */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            /* the B button is Luigi's for the normal form */
            hero_show_button(luigi, B_BUTTON, 0, -36, BUTTON_TAP);

            /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else
             * only a glimpse */
            if (gWorld->advance == ADVANCE_KNOWN)
                hero_show_button(mario, A_BUTTON, 0, -36, BUTTON_TAP);
            else if (gWorld->advance == ADVANCE_HINT)
                hero_show_button(mario, BUTTON_IF_LEARNED, 0, -36, BUTTON_TAP);

            /* a press of A, if the advanced form is known or hinted, takes the advanced form on */
            if (gWorld->advance != ADVANCE_NONE && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
            {
                battle_word_show(WORD_ADVANCE, mario, 22, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_ADVANCED << 12;
            }
            else if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 22, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            /* A miss in such a window */
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
                hero_hide_button(mario);
            }
            else if (mario->progress <= pressEnd &&
                     (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    hero_hide_button(mario);
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 22, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    /* a good press: the normal form has Luigi join, the advanced form turns Mario back */
    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd))
    {
        if (result == TIMING_HIT)
        {
            mario->timing &= 0xFFF;
            self->state = splash_bros_luigi_join;
            self->state(self);
            return;
        }

        if (result == TIMING_ADVANCED)
        {
            mario->timing &= 0xFFF;
            self->state = splash_adv_turn_back;
            self->state(self);
            return;
        }
    }

    /* the cue comes, and Luigi is no longer held */
    if (mario->step_reached(pressStart))
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        luigi->sprite->hold = 0;
    }

    /* Luigi is held again at the end of the window */
    if (mario->step_reached(pressEnd))
        luigi->sprite->hold = 1;

    /* Mario has arrived alone: he goes on to a solo dive */
    if (mario->arrived)
    {
        mario->path_start(16);
        effect_spawn_at(EFFECT_NONE, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        self->state = splash_bros_solo_dive_start;
    }
}

static void splash_bros_solo_dive_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        if (IN_PLAY(mario))
        {
            path_set_end(mario, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            path_set_accel(mario, 0, Q8(0.75));
        }

        mario->timing &= 0xFFF;
        self->state = splash_bros_solo_dive;
    }
}

/* ==========================================================================
 * Splash Bros: Mario's solo dive
 * ========================================================================== */

/* Mario dives alone onto the target: a press of A in time makes the stronger hit. */
static void splash_bros_solo_dive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    /* Mario speeds up on the way down */
    path_accel_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the A window: from 7 steps before the end to 5 after */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -20, 20, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -42, 20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press makes the stronger hit */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_SOLO_GOOD);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_SOLO_WEAK);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->pos.count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);

        mario->timing &= 0xFFF;
        mario->arrived = 1;
    }

    /* at the end Mario spreads out in the splash */
    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY(mario, MARIO_SPLASH_SPREAD, SPRITE_MARIO_SPLASH, ANIM_LOOP);
    }

    if (mario->arrived)
        self->state = splash_bros_solo_return;
}

static void splash_bros_solo_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(luigi, Q8(3.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
        play_sound(SE_BRO_JUMP, -1);

        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 40, Q8(7.8));
        mario->crouch_and_jump();
    }
}

/* ==========================================================================
 * Splash Bros: Luigi walks over, and the pair dive
 * ========================================================================== */

/* Meanwhile Luigi walks toward the target; he stops half way (splash_bros_luigi_stop). */
static void splash_bros_luigi_walk(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    HERO_GO_TO(luigi, target->aim_x(), target->aim_y(), 0, Q8(2.0));
    HERO_WALK(luigi);
    self->state = splash_bros_luigi_stop;
}

static void splash_bros_luigi_stop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->progress >= PATH_END / 2)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_PLAY(luigi, LUIGI_SPLASH_BRACE, SPRITE_LUIGI_SPLASH, ANIM_LOOP);
        luigi->sprite->hold = 1;
        luigi->state = NULL;
    }
}

static void splash_bros_luigi_join(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (IN_PLAY(luigi))
        luigi->state = splash_bros_luigi_wind_up;

    self->state = splash_bros_idle;
}

/* Luigi's states run the attack until he has reached Mario. */
static void splash_bros_idle(Actor *self) {}

static void splash_bros_luigi_wind_up(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_ACT(luigi, HERO_WIND_UP);
    self->state = splash_bros_luigi_leap;
}

/* Luigi hangs 30 px below Mario. */
static void splash_bros_pair_rise(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    luigi->pos.x = mario->pos.x;
    luigi->pos.y = mario->pos.y;
    luigi->pos.z = mario->pos.z - 30 * ONE_PIXEL;

    if (mario->arrived)
    {
        play_sound(SE_HEAVE, -1);
        luigi->pos.x = mario->pos.x;
        luigi->pos.y = mario->pos.y;
        luigi->pos.z = mario->pos.z;
        HERO_PLAY(mario, MARIO_SPLASH_WHEEL, SPRITE_MARIO_SPLASH, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, LUIGI_SPLASH_WHEEL, SPRITE_LUIGI_SPLASH, ANIM_HOLD_LAST);

        effect_spawn_at(EFFECT_PAIR_WHEEL, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL + 23, mario);
        self->state = splash_bros_pair_dive_start;
    }
}

static void splash_bros_pair_dive_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        if (IN_PLAY(mario))
        {
            path_set_end(mario, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            path_set_accel(mario, 0, Q8(0.75));
        }

        HERO_PLAY(mario, MARIO_SPLASH_TURN_DOWN, SPRITE_MARIO_SPLASH, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, LUIGI_SPLASH_TURN_DOWN, SPRITE_LUIGI_SPLASH, ANIM_HOLD_LAST);
        mario->timing &= 0xFFF;
        self->state = splash_bros_pair_dive;
    }
}

/* Mario dives with Luigi hanging under him: a press of A in time makes the stronger hit. */
static void splash_bros_pair_dive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pathEnd = PATH_END;
    s32 pressStart = PATH_END;

    /* Mario speeds up on the way down */
    path_accel_step(mario);
    gWorld->bothReturn = 1;

    s32 perFrame = mario->motionStart;
    s32 slowStart = pressStart + perFrame * -7;
    pressStart += perFrame * -5;
    s32 pressEnd = pathEnd + perFrame * 7;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the A window: from 5 steps before the end to 7 after */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -20, 20, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, -42, 20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -42, 20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press makes the stronger hit */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_PAIR_GOOD);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_PAIR_WEAK);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->pos.count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_3, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_3, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);

        mario->timing &= 0xFFF;
        mario->arrived = 1;
    }

    /* Luigi is moved to Mario's place, so they dive as one */
    luigi->pos.x = mario->pos.x;
    luigi->pos.y = mario->pos.y;
    luigi->pos.z = mario->pos.z;
    gWorld->bothReturn = 0;

    if (mario->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);

    /* at the end both bros show the dive picture, with a bump */
    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY(mario, MARIO_SPLASH_DIVE, SPRITE_MARIO_SPLASH, ANIM_LOOP);
        HERO_PLAY(luigi, LUIGI_SPLASH_DIVE, SPRITE_LUIGI_SPLASH, ANIM_LOOP);
    }

    if (mario->arrived)
        self->state = splash_bros_pair_return;
}

static void splash_bros_pair_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, luigi->baseZ / ONE_PIXEL + 40, Q8(7.8));
        luigi->crouch_and_jump();
        play_sound(SE_BRO_JUMP, -1);

        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 40, Q8(7.8));
        mario->crouch_and_jump();
    }
}

static void splash_bros_luigi_leap(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_JUMP_TO(luigi, mario->aim_x(), mario->aim_y(), mario->baseZ / ONE_PIXEL - 30,
                     mario->baseZ / ONE_PIXEL + 20, Q8(8.0));
        HERO_ACT(luigi, HERO_JUMP);
        self->state = splash_bros_luigi_catch;
    }
}

static void splash_bros_luigi_catch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        effect_spawn_at(EFFECT_ON_BRO, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        play_sound(SE_POP_UP, -1);
        luigi->path_start(20);

        Sprite *spriteA = mario->sprite;
        sprite_set_action(luigi, LUIGI_SPLASH_SPIN_UP, SPRITE_LUIGI_SPLASH, spriteA->frame);
        sprite_set_action(mario, spriteA->anim, spriteA->spriteId | ((spriteA->bank + 1) << 12),
                          spriteA->frame);
        self->state = splash_bros_pair_hang;
    }
}

static void splash_bros_pair_hang(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        if (IN_PLAY(mario))
            mario->state = splash_bros_pair_rise;

        luigi->state = NULL;
    }
}

/* ==========================================================================
 * Advanced form: Mario turns back over Luigi
 * ========================================================================== */

/* Mario flies on until he is over Luigi, or back the way he came when Luigi is behind him. */
static void splash_adv_turn_back(Actor *self)
{
    gWorld->advance = ADVANCE_RUNNING;

    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->baseX < mario->baseX)
    {
        mario->progress -= (mario->motionStart * mario->motionSpeed) / 128;
    }

    path_step(mario);

    if ((mario->pos.x - luigi->baseX) * (mario->baseX - luigi->baseX) <= 0)
    {
        mario->pos.x = luigi->baseX;
        mario->pos.y = luigi->baseY;
        HERO_PLAY(mario, MARIO_SPLASH_TURN_BACK, SPRITE_MARIO_SPLASH, ANIM_HOLD_LAST);
        mario->path_start(8);
        self->state = splash_adv_drop_start;
    }
}

static void splash_adv_drop_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_JUMP_TO(mario, luigi->aim_x(), luigi->aim_y(), luigi->aim_z() - 8, mario->baseZ / ONE_PIXEL + 32,
                     Q8(3.0));
        HERO_PLAY(luigi, LUIGI_SPLASH_CATCH, SPRITE_LUIGI_SPLASH, ANIM_HOLD_LAST);
        mario->timing &= 0xFFF;
        self->state = splash_adv_land_on_luigi;
    }
}

/* ==========================================================================
 * Advanced form: Luigi throws Mario back up
 * ========================================================================== */

/* Luigi has to throw Mario back up with B. */
static void splash_adv_land_on_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(mario);

    s32 zLimit = luigi->ofsZ - 12;

    /* Luigi is squashed more the closer Mario comes to his head */
    if (mario->pos.z / ONE_PIXEL < zLimit)
    {
        if (luigi->sprite->scaleY == Q8(1.0))
            play_sound(SE_SOFT_LANDING, -1);

        luigi->sprite->scaleY = DIV(mario->pos.z, zLimit);
    }

    s32 perFrame = mario->motionStart;
    s32 slowStart = -(perFrame << 3) + PATH_END;
    s32 goOnFrom = PATH_END + perFrame * -6;
    s32 pressStart = goOnFrom;
    s32 pressEnd = perFrame * 4 + PATH_END;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the B window: from 6 steps before the end to 4 after */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    /* a good press: Luigi throws Mario back up */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = splash_adv_launch;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_HOP, -1);

    if (IN_PLAY(mario))
    {
        path_set_end(mario, target->aim_x() - 8, target->aim_y(), target->aim_z() - 8, -1);
        mario->jump_over(target, 64);
        path_set_jump_speed(mario, Q8(6.0));
    }

    /* Mario flips in the air, and Luigi tosses him */
    HERO_PLAY(mario, HERO_FLIP, SPRITE_MARIO, ANIM_LOOP);
    HERO_PLAY(luigi, LUIGI_SPLASH_TOSS, SPRITE_LUIGI_SPLASH, ANIM_HOLD_LAST);
    self->state = splash_adv_low_hit;
}

/* Mario comes down on the target after Luigi's toss; Luigi stands up straight again meanwhile. */
static void splash_adv_low_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(mario);

    /* Luigi stretches back to full height, step by step */
    if (luigi->sprite->scaleY < Q8(1.0))
    {
        luigi->sprite->scaleY += 16;
        if (luigi->sprite->scaleY > Q8(1.0))
            luigi->sprite->scaleY = Q8(1.0);
    }

    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        HERO_PLAY(mario, MARIO_SPLASH_FLAIL, SPRITE_MARIO_SPLASH, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, HERO_STAND, SPRITE_LUIGI, ANIM_LOOP);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);

        /* Mario's blow from above on the target */
        s32 result = bro_attack_hit(mario, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_GRADE(SPLASH_HIT_ADV_LOW) |
                                        HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        if (result == ATTACK_ON_SPIKES)
        {
            hero_start_return(mario);
            return;
        }

        /* the weak-hit effect if the target is still up */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT_3, target->aim_x(), target->aim_y(), target->aim_z(), target);
        }

        /* Mario bounces off the target */
        mario->path_start(8);
        self->state = splash_adv_low_bounce;
    }
}

static void splash_adv_low_bounce(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_HOP, -1);
        HERO_JUMP_TO(mario, mario->aim_x() - 60, mario->aim_y(), 0, mario->baseZ / ONE_PIXEL + 40, Q8(5.0));
        HERO_PLAY(mario, HERO_FLIP_OFF, SPRITE_MARIO, ANIM_LOOP);
        self->state = splash_adv_low_land;
    }
}

static void splash_adv_low_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        mario->sprite->flipX = 1;
        self->state = splash_adv_low_return;
    }
}

static void splash_adv_low_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void splash_adv_launch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    play_sound(SE_LIFT_OFF, -1);
    effect_spawn_at(EFFECT_TOSS, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL, mario->pos.z / ONE_PIXEL,
                    mario);

    if (IN_PLAY(mario))
    {
        path_set_end(mario, target->aim_x(), target->aim_y(), target->aim_z() + 60, -1);
        mario->jump_over(target, 64);
        path_set_jump_speed(mario, Q8(6.0));
    }

    HERO_PLAY(mario, MARIO_SPLASH_SPIN_FAST, SPRITE_MARIO_SPLASH, ANIM_LOOP);
    HERO_PLAY(luigi, LUIGI_SPLASH_TOSS, SPRITE_LUIGI_SPLASH, ANIM_HOLD_LAST);
    self->state = splash_adv_rise;
}

static void splash_adv_rise(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (luigi->sprite->scaleY < Q8(1.0))
    {
        luigi->sprite->scaleY += 16;
        if (luigi->sprite->scaleY > Q8(1.0))
            luigi->sprite->scaleY = Q8(1.0);
    }

    if (mario->arrived)
    {
        HERO_PLAY(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH, ANIM_LOOP);
        mario->path_start(12);
        self->state = splash_adv_dive_start;
    }
}

static void splash_adv_dive_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        if (IN_PLAY(mario))
        {
            path_set_end(mario, target->aim_x(), target->aim_y(), target->aim_z() - 4, -1);
            path_set_accel(mario, 0, Q8(0.8)); /* start speed 0, acceleration 0.8 */
        }

        mario->timing &= 0xFFF;
        self->state = splash_adv_dive;
    }
}

/* ==========================================================================
 * Advanced form: the dive and the tumble
 * ========================================================================== */

/* Mario dives in the advanced form: his hit goes through the target, and a press of A makes it stronger. */
static void splash_adv_dive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_accel_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -6;
    s32 pressStart = pressEnd + perFrame * -4;
    pressEnd += perFrame * 2;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the A window: from 4 steps before the end to 2 after */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 46, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press: a stronger hit, and both blows go through the target */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES |
                   HIT_LANDS_ON | HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_ADV_GOOD);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES |
                   HIT_LANDS_ON | HIT_POPUP_ON_BODY) |
                  HIT_GRADE(SPLASH_HIT_ADV_WEAK);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->pos.count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_3, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_3, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);

        mario->timing &= 0xFFF;
        mario->arrived = 1;
    }

    if (mario->arrived == 0)
        return;

    /* Mario bounces off the target and spins like a drill */
    effect_spawn_at(EFFECT_BOUNCE, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL, mario);
    HERO_PLAY(mario, MARIO_SPLASH_DRILL, SPRITE_MARIO_SPLASH, ANIM_LOOP);
    HERO_PLAY(luigi, HERO_STAND, SPRITE_LUIGI, ANIM_LOOP);
    self->state = splash_adv_bounce_off;
}

static void splash_adv_bounce_off(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (IN_PLAY(mario))
        {
            path_set_end(mario, mario->aim_x() - 60, mario->aim_y(), 0, -1);
            mario->set_peak(mario->baseZ / ONE_PIXEL + 40); /* the arc's peak */
            path_set_jump_speed(mario, Q8(5.0));
        }

        HERO_PLAY(mario, MARIO_SPLASH_DRILL_OFF, SPRITE_MARIO_SPLASH, ANIM_LOOP);
        self->state = splash_adv_tumble;
    }
}

/* Mario tumbles down after the drill: he spins, and lands with a thud. */
static void splash_adv_tumble(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    /* the spin speeds up a third of the way down */
    if (mario->step_reached(PATH_END / 3) && IN_PLAY(mario))
    {
        sprite_set_action(mario, MARIO_SPLASH_SPIN_FAST, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    /* two thirds */
    if (mario->step_reached(PATH_END * 2 / 3) && IN_PLAY(mario))
    {
        sprite_set_action(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    /* Mario lands with a thud and a landing effect */
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = splash_adv_return;
    }
}

static void splash_adv_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}
