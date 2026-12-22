/* Chopper Bros. from Mario's jump on. Before he lands, B makes Luigi pop up under him, and Mario whirls over
 * the target with his hammer; A sends Luigi on under the enemy instead (advanced form): he throws it up, and
 * Mario hammers him down again in time for the next throw. The start of Knockback Bros. follows; the rest of it
 * is in jitter_place.c. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/sprite_fx.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/world_mode.h"
#include "hero/body_steps.h"
#include "hero/body_speed.h"
#include "hero/hero_inline.h"
#include "hero/pair_anim_start.h"
#include "hero/jitter_place.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

void chopper_bros_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        HERO_PLAY_LOOP(luigi, 2, 0x2062);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 0x18, AIM_Y(target), 0, -1);
            SET_JUMP_ARC(mario, 0x28, 0x399);
        }
        HERO_PLAY_ONCE(mario, 6, 0x2024);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = chopper_bros_fly;
    }
}

void chopper_bros_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 leadFar;
    s32 leadNear;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    full = PATH_END;
    path_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    rate = mario->motionStart;
    leadFar = end - rate * 20;
    leadNear = end - rate * 14;
    end += rate * 8;

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadFar, 40, mario, luigi, target);

        PRESS_WINDOW_FORK(mario, leadNear, end, 0x18, 0, -0x18, 0, -0x24, 0, 1, 0x2E, -8, mario, luigi,
                          target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_FORK_MISSED(mario, end, 0x2E, -8, mario, luigi, target);
        }
    }
    tmode = TIMING_RESULT(mario);

    if (tmode != TIMING_PENDING && step_in_window(mario, full, end))
    {
        if (tmode == TIMING_HIT)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, chopper_bros_lift_off);
            return;
        }
        if (tmode == TIMING_ADVANCED)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, chopper_adv_start);
            return;
        }
    }

    if (step_reached(mario, PATH_END) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_ONCE(mario, 0xB, 0x2033);
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7C, -1);
    HERO_PLAY_ONCE(mario, 0, 0x2024);
    HERO_PLAY_ONCE(luigi, 0xA, 0x2062);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0x10, -1);
        path_set_speed(mario, 0x100);
    }
    mario->motionStart = DIV(PATH_END, 4);
    self->state = chopper_bros_weak_swing;
}

void chopper_bros_weak_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(mario, 7, 0x2024);
        HERO_PLAY_ONCE(luigi, 0xB, 0x2062);
        effect_spawn_at(0x6E3, luigi->posX / 0x100 + 0x1C, luigi->posY / 0x100, luigi->posZ / 0x100 + 0x18,
                        luigi);
        HERO_START_PATH(mario, 5);
        self->state = chopper_bros_weak_hit;
    }
}

void chopper_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct ActorPart *partnerData;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x7D, -1);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x2FE6, target, -0x14, 0x10);
        self->state = chopper_bros_weak_recoil;
    }
}

void chopper_bros_weak_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 0x20, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 4, 0x500);
        }
        HERO_ACT_ONCE(mario, HERO_JUMP);
        self->state = chopper_bros_weak_return;
    }
}

void chopper_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
            luigi->state = chopper_bros_luigi_dig_out;
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void chopper_bros_luigi_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        luigi->sprite->oam.bits.flipX = 1;
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x18, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 0x20, 0x600);
        }
        self->state = chopper_bros_luigi_return;
    }
}

void chopper_bros_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void chopper_bros_lift_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 (*div)(s32, s32);

    if (ACTOR_ACTIVE(luigi))
        luigi->state = chopper_bros_luigi_pop_out;
    play_sound(0x62, -1);
    HERO_PLAY_LOOP(mario, 9, 0x2033);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, mario->baseX / 0x100, mario->baseY / 0x100, AIM_Z(target) + 6, -1);
        JUMP_ON_TOP(mario, target, 0x900, 0x30, 0x300);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = chopper_bros_rise;
}

/* World.layerFlags: slow everything down while a timed press is due. */
#define WORLD_SLOW_TIMING 8

/* body_speed_50 or body_speed_100, by the world's slow-timing flag. */
/* A at the top keeps Mario in the air for the whirl. */
void chopper_bros_rise(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 promptStart;
    s32 windowStart;
    s32 hitFrom;
    u16 windowEnd;
    u16 landing;
    s16 rate;
    s32 result;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    promptStart = PATH_END;
    windowStart = PATH_END;
    path_step(mario);
    rate = mario->motionStart;
    promptStart -= rate * 18;
    windowStart += rate * -12;
    hitFrom = windowStart;
    windowEnd = PATH_END;
    landing = PATH_END;
    if (mario->progress < windowEnd)
    {
        mario->flags.bits.absTarget = 0;
    }
    if ((TIMING_RESULT(mario) & 0xF) == TIMING_PENDING)
    {
        if (step_reached(mario, promptStart))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);

            bros_dim_background(0x4C, 0xC);
        }
        if (step_in_window(mario, windowStart, windowEnd))
        {
            hero_show_button(mario, 1, 0x18, 4, 1);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                battle_word_show(2, mario, -8, -0x24);
                SET_TIMING_RESULT(mario, TIMING_HIT);
            }
        }
        if ((TIMING_RESULT(mario) & 0xF) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, landing, mario, A_BUTTON, -8, -0x24, mario, luigi, target);
        }
    }
    result = TIMING_RESULT(mario) & 0xF;
    if (((result != TIMING_PENDING) && step_in_window(mario, hitFrom, landing)) && (result == TIMING_HIT))
    {
        if (ACTOR_ACTIVE(mario))
        {
            mario->state = chopper_bros_whirl_start;
        }
        return;
    }

    if (step_reached(mario, promptStart) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 10, 0x2033);
    }
    if (!mario->flags.motion.done)
    {
        return;
    }
    play_sound(0x65, -1);
    HERO_PLAY_LOOP(mario, 3, 0x2033);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
        path_set_accel(mario, 0, 0x66);
    }
    self->state = chopper_bros_short_fall;
}

/* sprite_set_action ids for a hero standing still, without and with a pose. */

/* One hit, when Mario passes the top of the target */
void chopper_bros_short_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 hitZ;

    path_accel_step(mario);
    hitZ = target->baseZ + (target->ofsZ << 8) - 0x400;
    if ((mario->posZ - hitZ) * (mario->baseZ - hitZ) < 0)
    {
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x6E3, target, 0, 0x14);
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, mario->posX / 0x100, mario->posY / 0x100 + 2, mario->posZ / 0x100, mario);
        HERO_PLAY_LOOP(mario, 5, 0x2033);
        self->state = chopper_bros_short_land;
    }
}

void chopper_bros_short_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void chopper_bros_luigi_pop_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x62, -1);
    effect_spawn_at(0x5DF, POS_PX(luigi), luigi);
    HERO_PLAY_ONCE(luigi, 3, 0x2062);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    self->state = chopper_bros_luigi_hop_off;
}

void chopper_bros_luigi_hop_off(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x20, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, 0x18, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->state = chopper_bros_luigi_land;
            hero_jump(luigi);
        }
    }
}

void chopper_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0x17, -1);
        SET_JUMP_ARC(mario, 0x18, 0x300);
    }
    self->state = chopper_adv_send_luigi;
}

void chopper_adv_send_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_PLAY_LOOP(mario, 1, 0x2024);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) + 0x18, AIM_Y(target), 0, -1);
            path_set_speed(luigi, 0x166);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = chopper_adv_burrow;
    }
}

/* Luigi on his way: B when he is under the target. Too late, and he passes below it while Mario strikes it
 * once. */
void chopper_adv_burrow(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 rate;
    s32 leadFar;
    s32 leadNear;
    s32 stepFull;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    path_step(luigi);
    rate = luigi->motionStart;
    leadFar = stepEnd - rate * 30;
    stepFull = leadNear = stepEnd - (((((rate << 1) + rate) << 2) + rate) << 1);
    stepEnd -= rate * 14;

    if (luigi->progress < stepEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, leadFar, 25, mario, luigi, target);

        PRESS_WINDOW_QUIET(luigi, leadNear, stepEnd, luigi, B_BUTTON, 0x18, 0, mario, luigi, target);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(luigi, stepEnd, luigi, B_BUTTON, mario, luigi, target);
        }
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepFull, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, chopper_adv_pop_up);
        return;
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x38, -1);
        HERO_PLAY_LOOP(luigi, 0xD, 0x2062);
        luigi->drawGroup = 0;
        luigi->drawDepth = 0;
        if (ACTOR_ACTIVE(luigi))
            luigi->state = chopper_adv_luigi_look_out;
        play_sound(0xAF, -1);
        HERO_PLAY_LOOP(mario, 9, 0x2024);
        HERO_START_PATH(mario, 5);
        self->state = chopper_adv_weak_hit;
    }
}

void chopper_adv_weak_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x7E, -1);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0, target, 0, 0);
        self->state = chopper_adv_weak_recoil;
    }
}

void chopper_adv_weak_recoil(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone) /* animation done */
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 0x20, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 2, 0x300);
        }
        HERO_ACT_ONCE(mario, HERO_FALL);
        self->state = chopper_adv_weak_land;
    }
}

void chopper_adv_weak_land(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_ACT_ONCE(mario, HERO_LAND);
        self->state = chopper_adv_weak_return;
    }
}

void chopper_adv_weak_return(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Out of the picture on the right, to come home from the left */
void chopper_adv_luigi_leave(struct Actor *self)
{
    struct Actor *luigi;
    s32 offsetY;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            offsetY = luigi->baseY / 0x100;
            path_set_end(luigi, battle_map_camera_x(focus_obj()) + 0x110,
                         battle_map_camera_y(focus_obj()) + offsetY, 0, -1);
            path_set_speed(luigi, 0x400);
        }
        HERO_REST(luigi);
        self->state = chopper_adv_luigi_come_home;
    }
}

void chopper_adv_luigi_come_home(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        luigi->posX -= 0x13000;
        luigi->baseX = luigi->posX;
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void chopper_bros_whirl_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    target->part->battleFlags.bits.staysUp = 1;
    HIT_TARGET(mario, target,
               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_HAMMER | HIT_PIERCES |
                   HIT_REACHES | HIT_POPUP_ON_BODY);
    SPAWN_HIT_EFFECT_AT(0x733, target, 0, 0x10);
    mario->work.dash.until = mario->progress + 0x28000;
    mario->work.dash.presses = 0;
    HERO_PLAY_LOOP(mario, 1, 0x2033);
    hero_show_button(mario, 1, 0x18, 4, 0);
    self->state = chopper_bros_whirl_down;
}

void chopper_bros_whirl_down(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, mario->baseX / 0x100, mario->baseY / 0x100, target->baseZ / 0x100, -1);
        path_set_speed(mario, 0x400);
    }
    HERO_START_PATH(mario, 50);
    hero_show_button(mario, 1, 0x18, 4, 0);
    self->state = chopper_bros_whirl;
}

/* Every press of A is another hit; while the player's help slows things down it takes three. The whirl ends
 * when the presses stop for too long. */
void chopper_bros_whirl(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);
    hero_show_button(mario, 1, 0x18, 4, 0);
    if (gSys.keys[1].pressed & A_BUTTON)
        mario->work.dash.presses++;
    if ((mario->motionSpeed == 0x100 && mario->work.dash.presses > 0) || mario->work.dash.presses > 2)
    {
        battle_word_show(2, mario, -8, -0x24);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 x;
            s32 y;
            x = AIM_X(target);
            y = AIM_Y(target);
            effect_spawn_at(0x733, x, y, 0x10, target);
        }
        mario->work.dash.until = mario->progress + 0x28000;
        mario->work.dash.presses = 0;
    }
    if (mario->work.dash.until < mario->progress)
        mario->flags.bits.absTarget = 1;
    if (!mario->flags.motion.done)
        return;

    play_sound(0x88, -1);
    body_speed_reset(mario, luigi, target);
    bros_undim_background();
    hero_hide_button(mario);
    target->part->battleFlags.bits.staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    HERO_RETURN_HOME(luigi, 0x400);

    if (mario->posZ == 0)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
    else
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, 0x66);
        }
        HERO_ACT_ONCE(mario, HERO_FALL);
        self->state = chopper_bros_whirl_land;
    }
}

void chopper_bros_whirl_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_ACT_ONCE(mario, HERO_LAND);
        self->state = chopper_bros_whirl_return;
    }
}

void chopper_bros_whirl_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void chopper_adv_pop_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->part->battleFlags.bits.staysUp = 1;
    target->work.partner.joined = 1;
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;
    effect_spawn_at(0x5DF, POS_PX(luigi), luigi);
    HERO_PLAY_ONCE(luigi, 4, 0x2062);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    HERO_START_PATH(luigi, 8);
    self->state = chopper_adv_push;
}

/* The target flies up as soon as Luigi's head reaches it. */
void chopper_adv_push(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target), AIM_Y(target), 0, -1);
            SET_JUMP_ARC(luigi, 0x20, 0x600);
        }
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        self->state = chopper_adv_luigi_jump;
    }
}

void chopper_adv_luigi_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 wideLo;
    u32 wideHi;
    u32 *partnerLink;
    s32 reached;
    s32 releaseStep;
    s32 progress;

    path_step(luigi);
    wideLo = luigi->dhStep;
    wideHi = luigi->ground;
    releaseStep = DIV(wideHi << 14, wideLo);
    if (luigi->timer > releaseStep)
    {
        reached = FALSE;
    }
    else
    {
        progress = luigi->progress;
        reached = TRUE;
        if (progress < releaseStep)
            reached = FALSE;
    }
    partnerLink = &target->work.partner.joined;
    if (reached != FALSE)
    {
        if (*partnerLink != 0)
        {
            *partnerLink = 0;
            battle_word_show(6, luigi, 0x2E, 8);
            target->part->battleFlags.bits.staysUp = 0;
        }
        HERO_ACT_ONCE(luigi, HERO_FALL);
    }
    if (*partnerLink != 0 && target->baseZ < (luigi->posZ + luigi->ofsZ) && ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;
    if (luigi->flags.motion.done)
    {
        HERO_STAND(luigi);
        HERO_PLAY_LOOP(mario, 1, 0x2024);
        HERO_START_PATH(mario, 0xA);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = chopper_adv_hammer_luigi;
    }
}

void chopper_adv_hammer_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 start;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    start = 0;
    path_advance_flagged(mario);

    if (mario->progress < end)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, start, 25, mario, luigi, target);

        PRESS_WINDOW(mario, start, end, mario, A_BUTTON, -0x18, 0, 1, -0x2A, 0x10, mario, luigi, target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, end, mario, A_BUTTON, -0x2A, 0x10, mario, luigi, target);
        }
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, start, end) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, chopper_adv_bury_luigi);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    if (ACTOR_ACTIVE(luigi))
        luigi->state = chopper_adv_luigi_stop;
    self = mario;
    HERO_PLAY_ONCE(self, 9, 0x2024);
    self->state = chopper_adv_stop;
}

void chopper_adv_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, 0x66);
        }
        HERO_ACT_ONCE(mario, HERO_FALL);
        self->state = chopper_adv_stop_land;
    }
}

void chopper_adv_stop_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_ACT_ONCE(mario, HERO_LAND);
        self->state = chopper_adv_stop_return;
    }
}

void chopper_adv_stop_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* State of the enemy: hit from below it flies up and back to its place, with the whole enemy if it is a part of
 * one. Enemies that dodge hammers do not mind. */
void chopper_adv_target_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *owner;
    struct ActorPart *part;
    void (*next)(struct Actor *);

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        next = NULL;
    }
    else
    {
        battle_word_show(2, luigi, 0x2E, 8);
        owner = self;
        play_sound(0x114, -1);

        self->part->battleFlags.bits.bit3 = 1;
        HIT_TARGET(mario, self,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(0x2E93, self, 0, 0x16);
        self->work.partner.joined = 0;
        if (self->part->link != NULL)
        {
            /* a multi-part object: data->first starts its list of parts */
            self->state = NULL;
            part = self->part;
            while (!part->template->status.bits.mainPart)
            {
                part = part->link;
            }
            self = &part->body;
            self->motionSpeed = owner->motionSpeed;
        }
        self->target = owner;
        if (ACTOR_ACTIVE(self))
        {
            path_set_end(self, HOME_PX(self->part), -1);
            SET_JUMP_ARC(self, self->part->homeZ / 0x100 + 0x60, 0x600);
        }
        next = chopper_adv_target_fly;
    }
    self->state = next;
}

void chopper_adv_luigi_walk_off(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 targetY;

    if (luigi->sprite->flags.bits.animDone)
    {
        luigi->baseX += 0x20 << 8;
        luigi->posX = luigi->baseX;
        if (ACTOR_ACTIVE(luigi))
        {
            targetY = luigi->baseY / 0x100;
            path_set_end(luigi, battle_map_camera_x(focus_obj()) + 0x110,
                         battle_map_camera_y(focus_obj()) + targetY, 0, -1);
            path_set_speed(luigi, 0x400);
        }
        HERO_REST(luigi);
        if (ACTOR_ACTIVE(luigi))
            luigi->state = chopper_adv_luigi_come_home;
    }
}

void chopper_adv_bury_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    self->target->work.partner.joined = 1;
    effect_spawn_at(0x2FE6, mario->posX / 0x100 + 0x1C, mario->posY / 0x100, mario->posZ / 0x100 + 0x10,
                    mario);
    HERO_PLAY_ONCE(mario, 2, 0x2025);
    HERO_START_PATH(mario, 5);
    self->state = chopper_adv_sink;
}

void chopper_adv_sink(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 remain;
    s32 newZ;

    path_advance_flagged(mario);
    remain = 0x4000 - mario->progress;
    if (remain >= 0 && mario->posZ != 0)
    {
        newZ = DIV(mario->posZ * remain, remain + mario->motionStart);
    }
    else
    {
        newZ = 0;
    }
    mario->posZ = newZ;
    if (mario->flags.motion.done)
    {
        play_sound(0x7D, -1);
        HERO_PLAY_ONCE(luigi, 1, 0x2062);
        self->state = chopper_adv_pick_delay;
    }
}

extern s8 gChopperDelayFirst[][2];
extern s8 gChopperDelayRange[];

/* How long this round waits: fixed for the first four, random after */
void chopper_adv_pick_delay(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    s16 frame;
    s32 jitterX;
    s32 jitterY;

    if (mario->sprite->flags.bits.animDone)
    {
        frame = TIMING_COUNT(mario);
        if ((u16)frame <= 3)
        {
            mario->dy = gChopperDelayFirst[frame][0];
            mario->dh = gChopperDelayFirst[TIMING_COUNT(mario)][1];
        }
        else
        {
            s8 *box = gChopperDelayRange;

            RAND_BETWEEN(jitterX, box[0], box[2]);
            marioPart->body.dy = jitterX;

            RAND_BETWEEN(jitterY, box[1], box[3]);
            mario->dh = jitterY;
        }
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = mario->dy != 0 ? DIV(PATH_END, mario->dy) : 0x4000;
            mario->progress = 0;
            mario->flags.bits.absTarget = 0;
        }
        self->state = chopper_adv_wait_fall;
    }
}

/* Until the target has come down far enough; a press here is too early. */
void chopper_adv_wait_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0 && ACTOR_ACTIVE(self))
        self->state = chopper_adv_slip;
    if (target->state != NULL)
    {
        if (target->baseZ < target->posZ)
            return;
        if (mario->dh < (target->posZ / 0x100))
            return;
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = chopper_adv_wait_press;
}

void chopper_adv_wait_press(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepStart = 0;
    path_advance_flagged(mario);

    if (mario->progress < stepEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, stepStart, 25, mario, luigi, target);

        PRESS_WINDOW_QUIET(mario, stepStart, stepEnd, luigi, B_BUTTON, 0x18, 0, mario, luigi, target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(mario, stepEnd, luigi, B_BUTTON, mario, luigi, target);
        }
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, chopper_adv_pop_up_again);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    HERO_START_PATH(mario, 1);
    self->state = chopper_adv_slip;
}

extern const s8 gChopperWindowFirst[][2]; /* x, y jitter for the first frames */
extern s8 gChopperWindowRange[];
extern const u8 gChopperMaxRounds[];

void chopper_adv_slip(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        target->work.partner.joined = 0;
        play_sound(0x30, -1);
        HERO_ACT_ONCE(mario, HERO_JUMP);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 8, -1);
            SET_JUMP_ARC(mario, 0x18, 0x400);
        }
        HERO_START_PATH(mario, 0xF);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_speed(luigi, 0x400);
        }
        HERO_START_PATH(luigi, 0xC);
        self->state = chopper_adv_slip_catch;
    }
}

void chopper_adv_slip_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_ONCE(luigi, 0xA, 0x2062);
        luigi->sprite->oam.bits.flipX = 1;
        self->state = chopper_adv_slip_carry;
    }
}

void chopper_adv_slip_carry(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_PLAY_LOOP(mario, 8, 0x2033);
        HERO_PLAY_LOOP(luigi, 0x10, 0x2062);
        luigi->sprite->oam.bits.flipX = 0;
        if (ACTOR_ACTIVE(mario))
        {
            data = mario->part;
            path_set_end(mario, data->homeX / 0x100 + 0x10, data->homeY / 0x100 + 0x18,
                         data->homeZ / 0x100 + 8, -1);
            path_set_speed(mario, 0x180);
        }
        self->state = chopper_adv_slip_jump_off;
    }
}

void chopper_adv_slip_jump_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    if (mario->flags.motion.done)
    {
        play_sound(0x2b, -1);
        HERO_JUMP_HOME_BY(mario, mario->part->homeZ / 0x100 + 0x20, 0x500, hero_jump);
        self = luigi;
        play_sound(0x38, -1);
        HERO_PLAY_ONCE(self, 0x11, 0x2062);
        luigi->drawGroup = 0;
        luigi->drawDepth = 0;
        self->state = chopper_adv_slip_dig_out;
    }
}

void chopper_adv_slip_dig_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_JUMP_HOME_BY(luigi, luigi->part->homeZ / 0x100 + 0x20, 0x500, hero_jump);
    }
}

void chopper_adv_pop_up_again(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->work.partner.joined = 1;
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
    {
        target->state = chopper_adv_target_launch;
    }
    effect_spawn_at(0x5DF, POS_PX(luigi), luigi);
    HERO_PLAY_ONCE(luigi, 4, 0x2062);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    HERO_START_PATH(luigi, 8);
    self->state = chopper_adv_push_again;
}

/* Picks the next window for Mario's hammer and ends the attack after the most rounds this Bros. level allows
 * (0: no end). */
void chopper_adv_push_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s16 count;
    s32 jitterX;
    s32 jitterY;
    s32 limit;

    path_advance_flagged(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;
    if (!luigi->flags.motion.done)
        return;
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(target), AIM_Y(target), 0, -1);
        SET_JUMP_ARC(luigi, 0x20, 0x600);
    }
    HERO_ACT_ONCE(luigi, HERO_JUMP);
    HERO_PLAY_ONCE(mario, 6, 0x2025);
    count = TIMING_COUNT(mario);
    if ((u16)count <= 2)
    {
        mario->dy = gChopperWindowFirst[count][0];
        mario->dh = gChopperWindowFirst[TIMING_COUNT(mario)][1];
    }
    else
    {
        const s8 *range = gChopperWindowRange;

        RAND_BETWEEN(jitterX, range[0], range[2]);
        mario->dy = jitterX;
        RAND_BETWEEN(jitterY, range[1], range[3]);
        mario->dh = jitterY;
    }
    mario->u.timing++;
    limit = gChopperMaxRounds[gWorld->turnFlags.bits.brosLevel];
    if (limit != 0 && limit <= TIMING_COUNT(mario))
    {
        if (ACTOR_ACTIVE(self))
            self->state = chopper_adv_finish;
    }
    else
        self->state = chopper_adv_luigi_jump_again;
}

void chopper_adv_luigi_jump_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 wideLo;
    u32 wideHi;
    u32 *link;
    s32 reached;
    s32 releaseStep;
    s32 progress;

    path_step(luigi);
    wideLo = luigi->dhStep;
    wideHi = luigi->ground;
    releaseStep = DIV(wideHi << 14, wideLo);
    if (luigi->timer > releaseStep)
    {
        reached = FALSE;
    }
    else
    {
        progress = luigi->progress;
        reached = TRUE;
        if (progress < releaseStep)
            reached = FALSE;
    }
    link = &target->work.partner.joined;
    if (reached != FALSE)
    {
        if (*link != 0)
        {
            *link = 0;
            battle_word_show(6, luigi, 0x2E, 8);
            target->part->battleFlags.bits.staysUp = 0;
        }
        HERO_ACT_ONCE(luigi, HERO_FALL);
    }
    if (*link != 0 && target->baseZ < (luigi->posZ + luigi->ofsZ) && ACTOR_ACTIVE(target))
        target->state = chopper_adv_target_launch;
    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        if (ACTOR_ACTIVE(self))
            self->state = chopper_adv_finish;
        play_sound(0xD0, -1);
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_STAND(luigi);
        HERO_START_PATH(mario, 0xC);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = chopper_adv_hammer_again;
    }
}

void chopper_adv_hammer_again(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 markA;
    s32 markA2;
    s32 markB;
    s32 rate;
    s32 lower;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    markA = 0x4000;
    markB = 0x4000;
    path_advance_flagged(mario);
    rate = mario->motionStart;
    lower = markA - rate * 12;
    markA += rate * mario->dy;
    markA2 = markA;
    markB += rate * mario->dh;

    if (mario->progress < markB)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lower, 25, mario, luigi, target);
        PRESS_WINDOW(mario, markA, markB, mario, A_BUTTON, -0x18, 0, 1, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, markB, mario, A_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);
    if (tmode != TIMING_PENDING && step_in_window(mario, markA2, markB) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, chopper_adv_bury_luigi);
        return;
    }

    if (step_reached(mario, markA) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 1, 0x2025);
    }

    if (!mario->flags.motion.done)
        return;

    target->work.partner.joined = 0;
    HERO_PLAY_ONCE(luigi, 0xF, 0x2062);
    if (ACTOR_ACTIVE(luigi))
        luigi->state = chopper_adv_luigi_stop;
    self = mario;
    HERO_PLAY_ONCE(self, 9, 0x2024);
    self->state = chopper_adv_mario_return;
}

void chopper_adv_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void chopper_adv_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        target->work.partner.joined = 0;
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void chopper_adv_luigi_stop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(luigi, 0xF, 0x2062);
    self->state = chopper_adv_luigi_walk_off;
}

void chopper_adv_target_fly(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->flags.motion.done)
    {
        self->state = NULL;
        target->state = chopper_adv_target_land;
    }
}

void chopper_adv_luigi_look_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(luigi, 0xE, 0x2062);
        self->state = chopper_adv_luigi_leave;
    }
}

void chopper_bros_luigi_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x2E, -1);
    effect_spawn_at(0x1E, POS_PX(luigi), luigi);
    luigi->state = NULL;
}

void chopper_bros_short_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 6, 0x2033);
        self->state = chopper_bros_short_return;
    }
}

void chopper_bros_luigi_dig_out(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x38, -1);
    HERO_PLAY_ONCE(luigi, 0xC, 0x2062);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    self->state = chopper_bros_luigi_hop;
}

void chopper_bros_wait_buried(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_ONCE(mario, 4, 0x2024);
        self->state = chopper_bros_jump;
    }
}

void chopper_bros_missed_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        self->state = chopper_bros_missed_return;
    }
}

void chopper_bros_get_ready(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(mario, 0, 0x2024);
        self->state = chopper_bros_raise_hammer;
    }
}

void chopper_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        self->state = chopper_bros_wait_luigi;
    }
}

/* State of the enemy: waits until Luigi is done with it. */
void chopper_adv_target_land(struct Actor *self)
{
    if (self->work.partner.joined == 0)
    {
        self->part->battleFlags.bits.staysUp = 0;
        if (self->part->hp == 0)
            enemy_defeat(self);
        else
            self->state = NULL;
    }
}

/* The first state of Knockback Bros. */
u32 knockback_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, knockback_bros_line_up);
    return 1;
}

void knockback_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *data;

    gWorld->brosMove = BROS_KNOCKBACK;
    gWorld->mode.bits.advance = (gParty->bros[1].hintHammer & 1) + (gParty->bros[1].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x88, -1);
    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        path_set_end(mario, data->homeX / 0x100 + 8, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
        path_set_speed(mario, 0x200);
    }
    HERO_PLAY_LOOP(mario, 0, 0x2034);
    if (ACTOR_ACTIVE(mario))
    {
        mario->state = NULL;
        actor_finish_path(mario);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        path_set_end(luigi, data->homeX / 0x100 - 0xA, data->homeY / 0x100 - 0x10, data->homeZ / 0x100, -1);
        path_set_speed(luigi, 0x200);
    }
    HERO_PLAY_LOOP(luigi, 0, 0x2063);
    self->state = knockback_bros_luigi_arrive;
}
