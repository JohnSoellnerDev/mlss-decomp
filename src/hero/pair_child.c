/* Fire Bros. (gMarioBrosAttacks[6]): Mario loads fireballs by mashing A and throws them to Luigi, who hammers
 * them at the target (B); without any, or when Luigi misses, his backside catches fire and he runs into the
 * target. In the advanced form Mario stands behind the target, catches the balls Luigi hits (A) and throws them
 * back, so that they pile up to one big ball, which he hammers down on the target (A). Mario's child is the
 * newest ball; the *_ball_* states belong to a ball (self), the others to Mario. */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/hero_inline.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

/* SET_JUMP_ARC for the newest ball */
#define SET_BALL_ARC(height, speed)               \
    {                                             \
        struct Actor *ball = mario->child;        \
        u16 peak = height;                        \
                                                  \
        ball->arcHeight = peak;                   \
        path_set_jump_speed(mario->child, speed); \
    }

/* Luigi's button for the ball that comes down on him, between two progresses of the ball: `hit` and `missed` are done
 * at the press */
#define PRESS_WINDOW_BALL(ball, start, end, mario, luigi, target, hit) \
    if (step_in_window(ball, start, end))                              \
    {                                                                  \
        hero_show_button(luigi, B_BUTTON, 0, -0x28, 0);                \
        if (gSys.keys[1].pressed & B_BUTTON)                           \
        {                                                              \
            hit;                                                       \
            hero_hide_button(luigi);                                   \
            press_mark_b_done();                                       \
            if (!press_others_open(B_BUTTON))                          \
            {                                                          \
                body_speed_reset(mario, luigi, target);                \
                bros_undim_background();                               \
            }                                                          \
            SET_TIMING_RESULT(ball, TIMING_PENDING);                   \
            (ball)->u.timing |= TIMING_HIT << 12;                      \
        }                                                              \
    }
#define PRESS_MISSED_BALL(ball, end, mario, luigi, target, missed)           \
    if (step_reached(ball, end))                                             \
    {                                                                        \
        press_mark_b_done();                                                 \
        SET_TIMING_RESULT(ball, TIMING_PENDING);                             \
        (ball)->u.timing |= TIMING_MISSED << 12;                             \
        body_speed_reset(mario, luigi, target);                              \
        bros_undim_background();                                             \
        hero_hide_button(luigi);                                             \
    }                                                                        \
    else if ((ball)->progress <= (end) && (gSys.keys[1].pressed & B_BUTTON)) \
    {                                                                        \
        press_mark_b_done();                                                 \
        if (!press_others_open(B_BUTTON))                                    \
        {                                                                    \
            SET_TIMING_RESULT(ball, TIMING_PENDING);                         \
            (ball)->u.timing |= TIMING_MISSED << 12;                         \
            body_speed_reset(mario, luigi, target);                          \
            bros_undim_background();                                         \
            hero_hide_button(luigi);                                         \
            missed;                                                          \
        }                                                                    \
    }

void fire_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        HERO_START_PATH(mario, 0x10);
        self->state = fire_bros_light;
    }
}

void fire_bros_light(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *child;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(mario, 0, 0x2036);
        child = actor_spawn_child(mario, 0x208A, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->sprite->depth = mario->sprite->depth + 3;
        child->posX += 14 << 8;
        child->posZ += 16 << 8;
        self->state = fire_bros_get_ready;
    }
}

void fire_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x158, -1);
        HERO_PLAY_LOOP(mario, 1, 0x2036);
        HERO_START_PATH(mario, 80);
        sprite_set_action(mario->child, 1, 0, 0);
        mario->child->sprite->flags.bits.mode = ANIM_LOOP;
        mario->work.press.hits = 0;
        mario->work.vars[1] = 0;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = fire_bros_load;
    }
}

/* Each press of A counts, but the balls it loads get ever more expensive. */
void fire_bros_load(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 start;
    s32 full;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    start = 0;
    full = PATH_END;
    path_advance_flagged(mario);

    if (mario->progress < full)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        if (step_reached_byte(mario, start))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            bros_dim_background(0x4C, 0xC);
        }

        PRESS_FIRST(mario, start, full, mario, A_BUTTON, 0x1E, 0);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(mario, full, mario, A_BUTTON, mario, luigi, target);
        }
    }
    tmode = TIMING_RESULT(mario);
    if (tmode != TIMING_PENDING && step_in_window(mario, start, full) && tmode == TIMING_HIT)
    {
        s32 n = mario->work.press.hits++;
        s32 limit;
        if (gWorld->turnFlags.bits.brosLevel == 0)
            limit = 8 - DIV(0x70, n + 0xF);
        else if (gWorld->turnFlags.bits.brosLevel == 1)
            limit = 0x14 - DIV(400, n + 0x15);
        else
            limit = 0x1E - DIV(900, n + 0x1F);
        if (mario->work.press.shots < limit)
        {
            mario->work.press.shots++;
            battle_word_show(3, mario, 0, -0x20);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
    }

    if (mario->flags.motion.done)
    {
        body_speed_reset(mario, luigi, target);
        bros_undim_background();
        hero_hide_button(mario);
        if (mario->work.press.shots > 0)
        {
            luigi->work.press.stage = 0;
            actor_release(mario->child);
            if (ACTOR_ACTIVE(mario))
                mario->state = fire_bros_throw;
        }
        else
        {
            play_sound(0xAE, -1);
            HERO_PLAY_ONCE(mario, 2, 0x2036);
            sprite_set_action(mario->child, 1, 0x2092, 0);
            mario->child->flags.bits.noShadow = 0;
            mario->child->sprite->flags.bits.mode = ANIM_LOOP;
            if (ACTOR_ACTIVE(mario->child))
            {
                s32 dx = (luigi->posX - mario->posX) / 0x200;
                path_set_end(mario->child, AIM_X(mario) + dx, AIM_Y(mario), 0, -1);
                SET_BALL_ARC(0x28, 0x500);
            }
            self->state = fire_bros_unloaded_hop;
        }
    }
}

/* No ball: the flame hops over to Luigi and sets him on fire. */
void fire_bros_unloaded_hop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario->child);
    if (mario->child->flags.motion.done)
    {
        play_sound(0x9C, -1);
        if (ACTOR_ACTIVE(mario->child))
        {
            path_set_end(mario->child, AIM_X(luigi) + 6, AIM_Y(luigi), 0xC, -1);
            SET_BALL_ARC(0x28, 0x500);
        }
        self->state = fire_bros_unloaded_catch;
    }
}

void fire_bros_unloaded_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario->child);
    if (mario->child->flags.motion.done)
    {
        sprite_set_action(mario->child, 0, 0, 0);
        mario->child->flags.bits.noShadow = 0;
        mario->child->sprite->flags.bits.mode = ANIM_LOOP;
        mario->child->drawDepth = luigi->drawDepth - 1;
        play_sound(0x104, -1);
        HERO_PLAY_LOOP(luigi, 0, 0x2065);
        HERO_START_PATH(luigi, 0x1E);
        self->state = fire_bros_unloaded_burn;
    }
}

void fire_bros_unloaded_burn(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0xA7, -1);
        HERO_PLAY_LOOP(luigi, 1, 0x2065);
        if (ACTOR_ACTIVE(luigi))
        {
            s32 offsetY = luigi->sprite->y;
            path_set_end(luigi, battle_map_camera_x(tracked_obj()) - 0x10,
                         battle_map_camera_y(tracked_obj()) + offsetY, 0, -1);
            path_set_speed(luigi, 0x380);
        }
        self->state = fire_bros_unloaded_run;
    }
}

void fire_bros_unloaded_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_ONCE(mario, 3, 0x2036);
        luigi->posX += 0x10E00;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += 0x10E00;
        mario->child->posY = target->posY;
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) + 8, AIM_Y(target), 0, -1);
            path_set_speed(luigi, 0x380);
        }
        self->state = fire_bros_unloaded_hit;
    }
}

void fire_bros_unloaded_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        HIT_TARGET(luigi, target,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_PIERCES | HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(0x7D, target, 0, 0);
        HERO_PLAY_ONCE(luigi, 2, 0x2065);
        self->state = fire_bros_unloaded_stop;
    }
}

void fire_bros_unloaded_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void fire_bros_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;

    self->target->part->battleFlags.bits.staysUp = 1;
    mario->work.press.shots--;
    child = actor_spawn_child(mario, 0, NULL);
    child->drawDepth = mario->drawDepth + 1;
    child->posX += 0xE00;
    child->posZ += 0x1000;
    child->flags.bits.noShadow = 0;
    child->flags.bits.ownDepth = 1;
    child->sprite->depth = mario->sprite->depth - 3;
    play_sound(0x9C, -1);
    HERO_PLAY_LOOP(child, 1, 0x2092);
    HERO_PLAY_ONCE(mario, 2, 0x2036);
    HERO_PLAY_ONCE(luigi, 0, 0x2054);
    if (ACTOR_ACTIVE(mario->child))
    {
        path_set_end(mario->child, AIM_X(luigi) + 6, AIM_Y(luigi), 0xC, -1);
        SET_BALL_ARC(0x64, 0x400);
    }
    SET_TIMING_RESULT(mario->child, TIMING_PENDING);
    self->state = fire_bros_strike;
}

void fire_bros_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    path_step(mario->child);
    rate = mario->child->motionStart;
    lead24 = stepEnd - rate * 24;
    lead22 = stepEnd - (rate * 12 - rate) * 2;
    mid = lead22;
    stepEnd -= rate * 9;

    if (mario->child->progress < stepEnd)
    {
        mario->child->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario->child) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario->child, lead24, 50, mario, luigi, target);

        PRESS_WINDOW_BALL(mario->child, mid, stepEnd, mario, luigi, target, (void)0);

        if (TIMING_RESULT(mario->child) == TIMING_PENDING)
        {
            PRESS_MISSED_BALL(mario->child, stepEnd, mario, luigi, target, (void)0);
        }
    }
    timerMode = TIMING_RESULT(mario->child);

    if (timerMode != TIMING_PENDING && step_in_window(mario->child, lead22, stepEnd) &&
        timerMode == TIMING_HIT)
    {
        if (luigi->work.press.stage <= 1)
        {
            luigi->work.press.stage++;
            battle_word_show(1, luigi, 0, -0x28);
        }
        else
        {
            battle_word_show(2, luigi, 0, -0x28);
        }
        mario->state = NULL;
        if (ACTOR_ACTIVE(mario->child))
            mario->child->state = fire_bros_ball_swing;
        return;
    }

    if (!mario->child->flags.motion.done)
        return;

    sprite_set_action(mario->child, 0, 0, 0);
    mario->child->flags.bits.noShadow = 1;
    mario->child->sprite->flags.bits.mode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    play_sound(0x104, -1);
    HERO_PLAY_LOOP(luigi, 0, 0x2065);
    HERO_START_PATH(luigi, 0x1E);
    self->state = fire_bros_missed_burn;
}

void fire_bros_missed_burn(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0xA7, -1);
        HERO_PLAY_LOOP(luigi, 1, 0x2065);
        if (ACTOR_ACTIVE(luigi))
        {
            s32 ownY = luigi->posY / 0x100;
            path_set_end(luigi, battle_map_camera_x(tracked_obj()) - 0x10,
                         battle_map_camera_y(tracked_obj()) + ownY, 0, -1);
            path_set_speed(luigi, 0x380);
        }
        self->state = fire_bros_missed_run;
    }
}

void fire_bros_missed_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_ONCE(mario, 3, 0x2036);
        luigi->posX += 0x10E00;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += 0x10E00;
        mario->child->posY = target->posY;
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) + 8, AIM_Y(target), 0, -1);
            path_set_speed(luigi, 0x380);
        }
        self->state = fire_bros_missed_hit;
    }
}

void fire_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigi->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x63, -1);
        HIT_TARGET(luigi, target,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES | HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(0x7D, target, 0, 0);
        HERO_PLAY_ONCE(luigi, 2, 0x2065);
        self->state = fire_bros_missed_stop;
    }
}

void fire_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Luigi swings his hammer at the ball. */
void fire_bros_ball_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0xAF, -1);
    HERO_PLAY_ONCE(luigi, 2, 0x2054);
    HERO_START_PATH(luigi, 8);
    self->state = fire_bros_ball_launch;
}

void fire_bros_ball_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(self);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7D, -1);
        if (ACTOR_ACTIVE(self))
        {
            path_set_end(self, AIM_PX(target) - 10, -1);
            JUMP_ON_TOP(self, target, 0x400, 0x20, 0x800);
        }
        self->sprite->oam.bits.flipX = 1;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->work.press.waiting = 1;
        SET_TIMING_RESULT(self, TIMING_PENDING);
        self->state = fire_bros_ball_fly;
    }
}

/* The ball flies to the target; A starts the advanced form. Mario throws the next ball while this one is on its
 * way. */
void fire_bros_ball_fly(struct Actor *self)
{
    s32 stepLo;
    s32 stepLoAfter;
    s32 stepEnd;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 rate;
    s32 leadStep;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        rate = mario->motionStart;
        leadStep = rate * 2;
        stepLo = rate << 2;
        stepLoAfter = stepLo;
        stepEnd = rate * 9;

        if (mario->progress < stepEnd)
            mario->flags.bits.absTarget = 0;

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(mario, leadStep, 30, mario, luigi, target);

            PRESS_WINDOW_SHOWN(mario, stepLo, stepEnd, mario, PRESS_KEY_A_OR_BOTH, A_BUTTON, 0x18, -0x18, 7,
                               0x20, -0x20, mario, luigi, target);

            if (TIMING_RESULT(mario) == TIMING_PENDING)
            {
                PRESS_MISSED(mario, stepEnd, mario, PRESS_KEY_A_OR_BOTH, 0x20, -0x20, mario, luigi, target);
            }
        }
        timerMode = TIMING_RESULT(mario);

        if (timerMode != TIMING_PENDING && step_in_window(mario, stepLoAfter, stepEnd) &&
            timerMode == TIMING_HIT)
        {
            if (ACTOR_ACTIVE(self))
                self->state = fire_adv_ball_reach_mario;
            if (ACTOR_ACTIVE(mario))
                mario->state = fire_adv_start;
            return;
        }
    }

    if (mario->work.press.shots > 0 && step_reached(self, stepEnd) && self->work.press.waiting != 0)
    {
        self->work.press.waiting = 0;
        if (ACTOR_ACTIVE(mario))
            mario->state = fire_bros_throw;
    }

    if (!self->flags.motion.done)
        return;

    play_sound(0x63, -1);
    SET_HIT_STATUS(self, 0x28, 0x100);
    resolve_contact_action(self, target, 0, 0,
                           HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_FIRE | HIT_PIERCES |
                               HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    SPAWN_HIT_EFFECT_AT(0x6A, target, 0, 0);
    actor_release(self);
    if (mario->child != NULL)
        return;
    if (mario->work.press.shots > 0)
        return;

    target->part->battleFlags.bits.staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    HERO_RETURN_HOME(luigi, 0x400);

    HERO_RETURN_HOME(mario, 0x400);
}

/* The ball floats up over Mario and joins the one that waits there: every second ball lets it grow by one
 * picture. */
void fire_adv_ball_join(struct Actor *self)
{
    struct Actor *node = &gWorld->slots[SLOT_MARIO]->body;
    u32 count;
    void (*next)(struct Actor *);

    self->posX = (self->posX * 0xE6 + node->posX * 0x1A) / 256;
    self->posY = (self->posY * 0xE6 + node->posY * 0x1A) / 256;
    self->posZ = (self->posZ * 0xE6 + 0x82000) / 256; /* 0x50 pixels up */
    if (self->baseZ + 0x80 < self->posZ)
        return;
    play_sound(0x120, -1);
    self->posZ -= 0x300;
    /* the ball that is up there is Mario's oldest child, the last one in the chain */
    for (;;)
    {
        node = node->child;
        if (node->child == NULL)
            break;
    }
    if (self != node)
    {
        actor_release(self);
        self = node;
    }
    else
    {
        self->work.vars[0] = 0;
    }
    count = self->work.vars[0] + 1;
    self->work.vars[0] = count;
    if ((((u8)count ^ 1) & 1) != 0 || self->sprite->anim > 0xA)
    {
        if (ACTOR_ACTIVE(self))
            next = fire_adv_ball_rest;
        else
            return;
    }
    else
    {
        self->showFlags.bits.shadow = DIV(count, 3);
        ACTOR_PLAY_ONCE(self, self->sprite->anim + 1, 0);
        next = fire_adv_ball_grown;
    }
    self->state = next;
}

void fire_adv_ball_rest(struct Actor *self)
{
    HERO_START_PATH(self, 8);
    self->state = fire_adv_ball_rest_wait;
}

void fire_adv_start(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
        SET_JUMP_ARC(mario, 0x14, 0x800);
    }
    HERO_ACT_ONCE(mario, HERO_JUMP);
    mario->sprite->oam.bits.flipX = 1;
    self->state = fire_adv_land;
}

void fire_adv_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x65, -1);
        HERO_STAND(luigi);
        HERO_STAND(mario);
        mario->sprite->oam.bits.flipX = 1;
        self->state = fire_adv_throw;
    }
}

void fire_adv_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *spawned;
    struct Actor *newest;

    if (mario->work.press.shots <= 0)
    {
        if (mario->child->state == NULL && ACTOR_ACTIVE(mario))
        {
            mario->state = fire_adv_jump_on_luigi;
        }
    }
    else
    {
        play_sound(0x9C, -1);
        mario->work.press.shots--;
        spawned = actor_spawn_child(mario, 0x208A, NULL);
        spawned->posX += 0xE00;
        spawned->posZ += 0x1000;
        spawned->flags.bits.noShadow = 0;
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = mario->sprite->depth - 3;
        HERO_PLAY_LOOP(spawned, 1, 0x2092);
        HERO_PLAY_ONCE(mario, 2, 0x2036);
        self->sprite->oam.bits.flipX = 0;
        HERO_PLAY_ONCE(luigi, 0, 0x2054);
        newest = mario->child;
        if (ACTOR_ACTIVE(newest))
        {
            path_set_end(newest, AIM_X(luigi) + 6, AIM_Y(luigi), 0xC, -1);
            SET_BALL_ARC(0x64, 0x400);
        }
        SET_TIMING_RESULT(mario->child, TIMING_PENDING);
        self->state = fire_adv_strike;
    }
}

void fire_adv_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    path_step(mario->child);
    rate = mario->child->motionStart;
    lead24 = end - rate * 24;
    lead22 = end - (rate * 12 - rate) * 2;
    mid = lead22;
    end -= rate * 9;

    if (mario->child->progress < end)
    {
        mario->child->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario->child) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario->child, lead24, 50, mario, luigi, target);

        PRESS_WINDOW_BALL(mario->child, mid, end, mario, luigi, target, battle_word_show(1, luigi, 0, -0x28));

        if (TIMING_RESULT(mario->child) == TIMING_PENDING)
        {
            PRESS_MISSED_BALL(mario->child, end, mario, luigi, target, battle_word_show(6, luigi, 0, -0x28));
        }
    }
    tmode = TIMING_RESULT(mario->child);

    if (tmode != TIMING_PENDING && step_in_window(mario->child, lead22, end) && tmode == TIMING_HIT)
    {
        if (luigi->work.press.stage <= 1)
        {
            luigi->work.press.stage++;
            battle_word_show(1, luigi, 0, -0x28);
        }
        else
        {
            battle_word_show(2, luigi, 0, -0x28);
        }
        mario->state = NULL;
        if (ACTOR_ACTIVE(mario->child))
            mario->child->state = fire_adv_ball_swing;
        return;
    }

    if (!mario->child->flags.motion.done)
        return;

    play_sound(0x104, -1);
    sprite_set_action(mario->child, 0, 0, 0);
    mario->child->flags.bits.noShadow = 1;
    mario->child->sprite->flags.bits.mode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    HERO_PLAY_ONCE(mario, 4, 0x2036);
    HERO_PLAY_ONCE(luigi, 3, 0x2065);
    self->state = fire_adv_missed_burn;
}

/* Luigi missed: the big ball falls down on Mario, who hits it on to the target. */
void fire_adv_missed_burn(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x11F, -1);
        HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);
        actor_release(mario->child);
        if (ACTOR_ACTIVE(mario->child))
        {
            path_set_end(mario->child, AIM_X(mario), AIM_Y(mario), (mario->baseZ / 256) + 8, -1);
            path_set_accel(mario->child, 0, 0x66);
        }
        self->state = fire_adv_missed_fall;
    }
}

void fire_adv_missed_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario->child);
    if (mario->child->flags.motion.done)
    {
        play_sound(0x9C, -1);
        HERO_PLAY_ONCE(mario, 5, 0x2036);
        if (ACTOR_ACTIVE(mario->child))
        {
            mario->child->state = fire_adv_missed_ball_launch;
        }
        self->state = fire_adv_missed_return;
    }
}

void fire_adv_missed_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (!mario->sprite->flags.bits.animDone)
        return;
    if (mario->child != NULL)
        return;
    play_sound(0x53, -1);
    HERO_RETURN_HOME(luigi, 0x400);
    HERO_RETURN_HOME(mario, 0x400);
}

void fire_adv_missed_ball_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *child = mario->child;

    if (ACTOR_ACTIVE(child))
    {
        path_set_end(child, AIM_PX(target) - 8, -1);
        SET_BALL_ARC(0x20, 0x800);
    }
    self->state = fire_adv_missed_ball_hit;
}

void fire_adv_missed_ball_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario->child);
    if (mario->child->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x55, -1);
        mario->child->statusArg.bits.value = 0x46;
        mario->child->statusExtra = 0x100;
        resolve_contact_action(mario->child, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_FIRE | HIT_PIERCES |
                                   HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
        mario->child->count++;
        SPAWN_HIT_EFFECT_AT(0x7D, target, 0, 0);
        self->state = fire_adv_missed_ball_end;
    }
}

void fire_adv_ball_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0xAF, -1);
    HERO_PLAY_ONCE(luigi, 2, 0x2054);
    HERO_START_PATH(luigi, 8);
    self->state = fire_adv_ball_launch;
}

void fire_adv_ball_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(self);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7D, -1);
        if (ACTOR_ACTIVE(self))
        {
            path_set_end(self, AIM_PX(target) - 10, -1);
            JUMP_ON_TOP(self, target, 0x400, 0x20, 0x800);
        }
        self->sprite->oam.bits.flipX = 1;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->work.press.waiting = 1;
        SET_TIMING_RESULT(self, TIMING_PENDING);
        self->state = fire_adv_ball_fly;
    }
}

void fire_adv_ball_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 windowStart;
    s32 windowStart2;
    s32 windowEnd;
    s32 rate;
    s32 leadMark;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;
    rate = mario->motionStart;
    leadMark = rate * 2;
    windowStart = rate * 4;
    windowStart2 = windowStart;
    windowEnd = rate * 9;

    if (mario->progress < windowEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadMark, 30, mario, luigi, target);
        PRESS_WINDOW(mario, windowStart, windowEnd, mario, A_BUTTON, 0x18, -0x18, 1, 0x20, -0x20, mario,
                     luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, windowEnd, mario, A_BUTTON, 0x20, -0x20, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);

    if (timerMode != TIMING_PENDING && step_in_window(mario, windowStart2, windowEnd) &&
        timerMode == TIMING_HIT)
    {
        if (ACTOR_ACTIVE(self))
            self->state = fire_adv_ball_reach_mario;
        if (ACTOR_ACTIVE(mario))
            mario->state = fire_adv_start;
        return;
    }

    if (step_reached(self, windowEnd) && self->work.press.waiting != 0)
    {
        self->work.press.waiting = 0;
        if (ACTOR_ACTIVE(mario))
            mario->state = fire_adv_throw;
    }

    if (!self->flags.motion.done)
        return;

    play_sound(0x63, -1);
    SET_HIT_STATUS(self, 0x28, 0x100);
    resolve_contact_action(self, target, 0, 0,
                           HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_FIRE | HIT_PIERCES |
                               HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    SPAWN_HIT_EFFECT_AT(0x6A, target, 0, 0);
    self->state = fire_bros_ball_end;
}

/* All balls are up: Mario jumps off Luigi's head up to the big ball. */
void fire_adv_jump_on_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x2B, -1);
    HERO_ACT_ONCE(mario, HERO_JUMP);
    mario->sprite->oam.bits.flipX = 1;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(luigi) - 0x14, -1);
        JUMP_ON_TOP(mario, luigi, 4, 2, 0x500);
    }
    self->state = fire_adv_jump_to_ball;
}

void fire_adv_jump_to_ball(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s32 squashHeight;
    s32 zA;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(mario);
    squashHeight = luigi->ofsZ - 4;
    zA = mario->posZ;
    if (zA < mario->baseZ && zA < luigi->posZ + (squashHeight << 8))
    {
        luigi->sprite->scaleY = DIV(zA, squashHeight);
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2B, -1);
        mario->sprite->oam.bits.flipX = 0;
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario->child) - 0x14, AIM_Y(mario->child), mario->child->baseZ / 0x100,
                         -1);
            SET_JUMP_ARC(mario, mario->child->baseZ / 0x100 + 2, 0x500);
        }
        HERO_PLAY_ONCE(mario, 7, 0x2036);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = fire_adv_final_swing;
    }
}

void fire_adv_final_swing(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 full;
    s32 rate;
    s32 start;
    s32 end;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);

    if (luigi->sprite->scaleY <= 0xFF)
    {
        luigi->sprite->scaleY += 0x10;
        if (luigi->sprite->scaleY > 0x100)
            luigi->sprite->scaleY = 0x100;
    }

    rate = mario->motionStart;
    start = -(rate << 2) + 0x4000;
    full = PATH_END;
    end = full + (rate << 3);

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, start, 40, mario, luigi, target);

        PRESS_WINDOW(mario, full, end, mario, A_BUTTON, 0x20, 0, 2, 0x2E, 0, mario, luigi, target);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, end, mario, A_BUTTON, 0x2E, 0, mario, luigi, target);
        }
    }
    tmode = TIMING_RESULT(mario);
    if (tmode != 0 && step_in_window(mario, full, end) && tmode > 1)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, fire_adv_good_strike);
        return;
    }

    if (step_reached(mario, full) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 8, 0x2036);
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x88, -1);
    child = mario->child;
    if (ACTOR_ACTIVE(child))
        child->state = fire_adv_weak_ball_drop;
    HERO_PLAY_LOOP(mario, 9, 0x2036);
    self->state = fire_adv_weak_hang;
}

void fire_adv_weak_hang(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, 0x66);
        }
        HERO_PLAY_ONCE(mario, 0xB, 0x2036);
        self->state = fire_adv_weak_fall;
    }
}

void fire_adv_weak_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_accel_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_LOOP(mario, 0xC, 0x2036);
        self->state = (void(*))fire_adv_weak_return;
    }
}

void fire_adv_weak_return(void)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* The ball bounces on the ground halfway to the target. */
void fire_adv_weak_ball_drop(struct Actor *self)
{
    s32 midX;
    struct Actor *target;

    target = self->target;
    if (ACTOR_ACTIVE(self))
    {
        midX = ((target->baseX + self->baseX) / 0x100 + target->ofsX) / 2;
        path_set_end(self, midX, ((target->baseY + self->baseY) / 0x100 + target->ofsY) / 2, 0, -1);
        SET_JUMP_ARC(self, self->baseZ / 0x100 + 2, 0x300);
    }
    self->state = fire_adv_weak_ball_bounce;
}

void fire_adv_weak_ball_bounce(struct Actor *self)
{
    s32 height;
    struct Actor *target;
    s32 partnerZ;
    s32 ofsZ;
    s32 midX;
    s32 clearance;

    target = self->target;
    path_step(self);
    if (self->flags.motion.done)
    {
        play_sound(0x9C, -1);
        if (ACTOR_ACTIVE(self))
        {
            midX = ((target->baseX + self->baseX) / 0x100 + target->ofsX) / 2;
            path_set_end(self, midX, ((target->baseY + self->baseY) / 0x100 + target->ofsY) / 2, 0, -1);
            partnerZ = target->posZ / 0x100;
            ofsZ = target->ofsZ;
            clearance = (0x50 - (partnerZ + ofsZ)) / 2;
            if (target == &target->part->body)
            {
                height = ofsZ;
            }
            else
            {
                actor_load_touch_box(target, 0);
                height = target->boxMaxZ;
            }
            height += target->baseZ / 0x100;
            height += DIV(clearance * clearance, clearance + height * height / 0x40);
            self->arcHeight = height;
            path_set_jump_speed(self, 0x500);
        }
        self->state = fire_adv_weak_ball_hit;
    }
}

void fire_adv_weak_ball_hit(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    path_step(self);
    if (self->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x55, -1);
        SET_HIT_STATUS(self, 0x19, 0x100);
        resolve_contact_action(self, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_FIRE | HIT_PIERCES |
                                   HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            switch (self->sprite->anim - 3)
            {
            case 0:
            case 2:
            case 4:
            case 6:
            case 8:
                SPAWN_EFFECT_AT(0x7D, target, 0, 0);
                break;
            default:
                SPAWN_EFFECT_AT(0, target, 0, 0);
                break;
            }
        }
        if (ACTOR_ACTIVE(self))
        {
            self->state = fire_bros_ball_end;
        }
    }
}

void fire_adv_good_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *childBody;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    play_sound(0x85, -1);
    childBody = mario->child;
    if (ACTOR_ACTIVE(childBody))
    {
        childBody->state = fire_adv_good_ball_launch;
    }
    HERO_PLAY_LOOP(mario, 9, 0x2036);
    self->state = fire_adv_good_hang;
}

void fire_adv_good_hang(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, 0x66);
        }
        HERO_PLAY_ONCE(mario, 0xA, 0x2036);
        self->state = fire_adv_good_fall;
    }
}

void fire_adv_good_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_accel_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x65, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_ACT_ONCE(mario, HERO_LAND);
        self->state = (void(*))fire_adv_good_return;
    }
}

void fire_adv_good_return(void)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void fire_adv_good_ball_launch(struct Actor *self)
{
    struct Actor *target = self->target;

    switch (self->sprite->anim)
    {
    case 3:
        effect_spawn_at(0x3002, POS_PX(self), self);
        break;
    case 5:
        effect_spawn_at(0x3002, POS_PX(self), self);
        break;
    case 7:
        effect_spawn_at(0x3002, POS_PX(self), self);
        break;
    case 9:
        effect_spawn_at(0x3002, POS_PX(self), self);
        break;
    case 11:
        effect_spawn_at(0x3002, POS_PX(self), self);
        break;
    default:
        effect_spawn_at(0, POS_PX(self), self);
        break;
    }
    if (ACTOR_ACTIVE(self))
    {
        path_set_end(self, AIM_X(target) - 8, AIM_Y(target), AIM_Z(target) - 8, -1);
        path_set_accel(self, 0x500, 0x33);
    }
    self->state = fire_adv_good_ball_hit;
}

void fire_adv_good_ball_hit(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    path_accel_step(self);
    if (self->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x9D, -1);
        SET_HIT_STATUS(self, 0x5F, 0x100);
        resolve_contact_action(self, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_FIRE | HIT_PIERCES |
                                   HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            switch (self->sprite->anim)
            {
            case 3:
                SPAWN_EFFECT_AT(0x2EAC, target, 0, 0);
                break;
            case 5:
                SPAWN_EFFECT_AT(0x2EC5, target, 0, 0);
                break;
            case 7:
                SPAWN_EFFECT_AT(0x2EE3, target, 0, 0);
                break;
            case 9:
                SPAWN_EFFECT_AT(0x2F01, target, 0, 0);
                break;
            case 11:
                SPAWN_EFFECT_AT(0x2F1F, target, 0, 0);
                break;
            default:
                SPAWN_EFFECT_AT(0, target, 0, 0);
                break;
            }
        }
        if (ACTOR_ACTIVE(self))
        {
            self->state = fire_bros_ball_end;
        }
    }
}

void fire_bros_ball_end(struct Actor *self)
{
    actor_release(self);
}

void fire_adv_missed_ball_end(struct Actor *self)
{
    actor_release(gWorld->slots[SLOT_MARIO]->body.child);
}

void fire_adv_ball_rest_wait(struct Actor *self)
{
    path_advance_flagged(self);
    if (self->flags.motion.done)
    {
        self->state = NULL;
    }
}

void fire_adv_ball_grown(struct Actor *self)
{
    struct Sprite *sprite;

    sprite = self->sprite;
    if (sprite->flags.bits.animDone)
    {
        ACTOR_PLAY_LOOP(self, sprite->anim + 1, 0);
        self->state = NULL;
    }
}

void fire_adv_ball_reach_mario(struct Actor *self)
{
    struct Actor *mario;
    s32 ax;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    ax = mario->posX;
    if (self->posX < ax - 0x800 || (mario->posZ + (mario->ofsZ << 8) < self->posZ && ax + 0x800 < self->posX))
    {
        path_step(self);
        return;
    }
    play_sound(0x9C, -1);
    self->state = fire_adv_ball_join;
}

void fire_bros_missed_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        actor_release(mario->child);
        play_sound(0x38, -1);
        HERO_PLAY_ONCE(luigi, 0, 0x2009);
        self->state = fire_bros_missed_return;
    }
}

void fire_bros_unloaded_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        actor_release(mario->child);
        play_sound(0x38, -1);
        HERO_PLAY_ONCE(luigi, 0, 0x2009);
        self->state = fire_bros_unloaded_return;
    }
}

void fire_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        self->state = fire_bros_wait_luigi;
    }
}
