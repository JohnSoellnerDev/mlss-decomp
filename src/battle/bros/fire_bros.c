/* Fire Bros. (gMarioBrosAttacks[6]): Mario loads fireballs by mashing A and throws them to Luigi, who hammers
 * them at the target (B); without any, or when Luigi misses, his backside catches fire and he runs into the
 * target. In the advanced form Mario stands behind the target, catches the balls Luigi hits (A) and throws
 * them back, so that they pile up to one big ball, which he hammers down on the target (A). Mario's child
 * is the newest ball; the *_ball_* states belong to a ball (self), the others to Mario. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/fire_bros.h"
#include "battle/bros/hero_inline.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/timed_press.h"
#include "battle/bros/world_mode.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define EFFECT_FIRE_RING 0x3002 /* behind the big fire ball */

/* SET_JUMP_ARC for the newest ball */
#define SET_BALL_ARC(height, speed)               \
    {                                             \
        struct Actor *ball = mario->child;        \
        u16 peak = height;                        \
                                                  \
        ball->arcHeight = peak;                   \
        path_set_jump_speed(mario->child, speed); \
    }

/* Luigi's button for the ball that comes down on him, between two progresses of the ball: `hit` and `missed`
 * are done at the press */
#define PRESS_WINDOW_BALL(ball, start, end, mario, luigi, target, hit) \
    if (step_in_window(ball, start, end))                              \
    {                                                                  \
        hero_show_button(luigi, B_BUTTON, 0, -40, BUTTON_TAP);         \
        if (gSys.keys[1].pressed & B_BUTTON)                           \
        {                                                              \
            hit;                                                       \
            hero_hide_button(luigi);                                   \
            press_mark_b_done();                                       \
                                                                       \
            if (!press_others_open(B_BUTTON))                          \
            {                                                          \
                body_speed_reset(mario, luigi, target);                \
                bros_undim_background();                               \
            }                                                          \
                                                                       \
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
                                                                             \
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

/* ==========================================================================
 * The normal form
 * ========================================================================== */

/* The first state of Fire Bros. */
u32 fire_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, fire_bros_line_up);
    return 1;
}

void fire_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    gWorld->brosMove = BROS_FIRE;
    gWorld->mode.advance =
        (gParty->bros[PARTY_MARIO].hintHand & 1) + (gParty->bros[PARTY_MARIO].advancedHand & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(battle_map()) + 12, battle_map_camera_y(battle_map()) + 100,
                     0, -1);
        path_set_speed(luigi, FIXED(2));
    }

    luigi->targetY = PATH_BETWEEN(TO_PIXELS(luigi->baseY), TO_PIXELS(target->baseY));
    HERO_WALK_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, battle_map_camera_x(battle_map()) + 80, battle_map_camera_y(battle_map()) + 100,
                     0, -1);
        path_set_speed(mario, FIXED(2));
    }

    mario->targetY = PATH_BETWEEN(TO_PIXELS(mario->baseY), TO_PIXELS(target->baseY));
    HERO_WALK(mario);
    self->state = fire_bros_mario_arrive;
}

void fire_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        HERO_START_PATH(mario, 16);
        self->state = fire_bros_light;
    }
}

void fire_bros_light(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *child;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(mario, MARIO_FIRE_RAISE_HAND, SPRITE_MARIO_FIRE);

        child = actor_spawn_child(mario, SPRITE_FLAME, NULL);
        child->flags.noShadow = 1;
        child->flags.ownDepth = 1;
        child->sprite->depth = mario->sprite->depth + 3;
        child->posX += PIXELS(14);
        child->posZ += PIXELS(16);

        self->state = fire_bros_get_ready;
    }
}

void fire_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_HAND_FULL, -1);
        HERO_PLAY_LOOP(mario, MARIO_FIRE_HOLD, SPRITE_MARIO_FIRE);
        HERO_START_PATH(mario, 80);
        PLAY_LOOP(mario->child, HAND_LIGHT_FULL);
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
    s32 pressStart;
    s32 pressEnd;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_advance_flagged(mario);

    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        if (step_reached_byte(mario, pressStart))
        {
            if (gWorld->brosFlags.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        PRESS_FIRST(mario, pressStart, pressEnd, mario, A_BUTTON, 30, 0);

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(mario, pressEnd, mario, A_BUTTON, mario, luigi, target);
        }
    }

    result = TIMING_RESULT(mario);
    if (GOOD_PRESS_IN(result, mario, pressStart, pressEnd))
    {
        s32 n = mario->work.press.hits++;
        s32 limit;

        if (gWorld->turnFlags.brosLevel == 0)
            limit = 8 - DIV(112, n + 15);
        else if (gWorld->turnFlags.brosLevel == 1)
            limit = 20 - DIV(400, n + 21);
        else
            limit = 30 - DIV(900, n + 31);

        if (mario->work.press.shots < limit)
        {
            mario->work.press.shots++;
            battle_word_show(WORD_OK, mario, 0, -32);
        }

        SET_TIMING_RESULT(mario, TIMING_PENDING);
    }

    if (mario->flags.arrived)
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
            play_sound(SE_TAKE_HOLD, -1);
            HERO_PLAY_ONCE(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE);
            PLAY_SPRITE(mario->child, FIRE_BALL_FLY, SPRITE_FIRE_BALL);
            mario->child->flags.noShadow = 0;
            mario->child->sprite->flags.mode = ANIM_LOOP;

            if (ACTOR_ACTIVE(mario->child))
            {
                s32 dx = (luigi->posX - mario->posX) / FIXED(2);

                path_set_end(mario->child, AIM_X(mario) + dx, AIM_Y(mario), 0, -1);
                SET_BALL_ARC(40, FIXED(5));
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
    if (mario->child->flags.arrived)
    {
        play_sound(SE_FIRE_BALL, -1);

        if (ACTOR_ACTIVE(mario->child))
        {
            path_set_end(mario->child, AIM_X(luigi) + 6, AIM_Y(luigi), 12, -1);
            SET_BALL_ARC(40, FIXED(5));
        }

        self->state = fire_bros_unloaded_catch;
    }
}

void fire_bros_unloaded_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario->child);
    if (mario->child->flags.arrived)
    {
        PLAY(mario->child, FIRE_BALL_BURN);
        mario->child->flags.noShadow = 0;
        mario->child->sprite->flags.mode = ANIM_LOOP;
        mario->child->drawDepth = luigi->drawDepth - 1;
        play_sound(SE_BURNT, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_FIRE_NOTICE, SPRITE_LUIGI_FIRE);
        HERO_START_PATH(luigi, 30);

        self->state = fire_bros_unloaded_burn;
    }
}

void fire_bros_unloaded_burn(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_DIVE, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_FIRE_PANIC, SPRITE_LUIGI_FIRE);
        if (ACTOR_ACTIVE(luigi))
        {
            s32 offsetY = luigi->sprite->y;

            path_set_end(luigi, battle_map_camera_x(battle_map()) - 16,
                         battle_map_camera_y(battle_map()) + offsetY, 0, -1);
            path_set_speed(luigi, FIXED(3.5));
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

    if (luigi->flags.arrived)
    {
        HERO_PLAY_ONCE(mario, MARIO_FIRE_LOOK_ROUND, SPRITE_MARIO_FIRE);
        luigi->posX += PIXELS(270);
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += PIXELS(270);
        mario->child->posY = target->posY;

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) + 8, AIM_Y(target), 0, -1);
            path_set_speed(luigi, FIXED(3.5));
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

    if (luigi->flags.arrived)
    {
        play_sound(SE_BUMP, -1);
        HIT_TARGET(luigi, target,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_PIERCES | HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(EFFECT_FIRE_HIT_BIG, target, 0, 0);
        HERO_PLAY_ONCE(luigi, LUIGI_FIRE_RUN, SPRITE_LUIGI_FIRE);

        self->state = fire_bros_unloaded_stop;
    }
}

void fire_bros_unloaded_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void fire_bros_throw(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;

    self->target->part->battleFlags.staysUp = 1;

    mario->work.press.shots--;
    child = actor_spawn_child(mario, 0, NULL);
    child->drawDepth = mario->drawDepth + 1;
    child->posX += PIXELS(14);
    child->posZ += PIXELS(16);
    child->flags.noShadow = 0;
    child->flags.ownDepth = 1;
    child->sprite->depth = mario->sprite->depth - 3;
    play_sound(SE_FIRE_BALL, -1);
    HERO_PLAY_LOOP(child, FIRE_BALL_FLY, SPRITE_FIRE_BALL);

    HERO_PLAY_ONCE(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE);
    HERO_PLAY_ONCE(luigi, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER);

    if (ACTOR_ACTIVE(mario->child))
    {
        path_set_end(mario->child, AIM_X(luigi) + 6, AIM_Y(luigi), 12, -1);
        SET_BALL_ARC(100, FIXED(4));
    }

    SET_TIMING_RESULT(mario->child, TIMING_PENDING);
    self->state = fire_bros_strike;
}

void fire_bros_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;
    s32 pressStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;

    path_step(mario->child);
    perFrame = mario->child->motionStart;
    slowStart = pressEnd - perFrame * 24;
    goOnFrom = pressEnd - (perFrame * 12 - perFrame) * 2;
    pressStart = goOnFrom;
    pressEnd -= perFrame * 9;

    if (mario->child->progress < pressEnd)
        mario->child->flags.arrived = 0;

    if (TIMING_RESULT(mario->child) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario->child, slowStart, 50, mario, luigi, target);

        PRESS_WINDOW_BALL(mario->child, pressStart, pressEnd, mario, luigi, target, (void)0);

        if (TIMING_RESULT(mario->child) == TIMING_PENDING)
        {
            PRESS_MISSED_BALL(mario->child, pressEnd, mario, luigi, target, (void)0);
        }
    }

    result = TIMING_RESULT(mario->child);

    if (GOOD_PRESS_IN(result, mario->child, goOnFrom, pressEnd))
    {
        if (luigi->work.press.stage <= 1)
        {
            luigi->work.press.stage++;
            battle_word_show(WORD_GOOD, luigi, 0, -40);
        }
        else
        {
            battle_word_show(WORD_GREAT, luigi, 0, -40);
        }

        mario->state = NULL;
        if (ACTOR_ACTIVE(mario->child))
            mario->child->state = fire_bros_ball_swing;
        return;
    }

    if (!mario->child->flags.arrived)
        return;

    PLAY(mario->child, FIRE_BALL_BURN);
    mario->child->flags.noShadow = 1;
    mario->child->sprite->flags.mode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    play_sound(SE_BURNT, -1);
    HERO_PLAY_LOOP(luigi, LUIGI_FIRE_NOTICE, SPRITE_LUIGI_FIRE);
    HERO_START_PATH(luigi, 30);

    self->state = fire_bros_missed_burn;
}

void fire_bros_missed_burn(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_DIVE, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_FIRE_PANIC, SPRITE_LUIGI_FIRE);
        if (ACTOR_ACTIVE(luigi))
        {
            s32 ownY = TO_PIXELS(luigi->posY);

            path_set_end(luigi, battle_map_camera_x(battle_map()) - 16,
                         battle_map_camera_y(battle_map()) + ownY, 0, -1);
            path_set_speed(luigi, FIXED(3.5));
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

    if (luigi->flags.arrived)
    {
        HERO_PLAY_ONCE(mario, MARIO_FIRE_LOOK_ROUND, SPRITE_MARIO_FIRE);
        luigi->posX += PIXELS(270);
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += PIXELS(270);
        mario->child->posY = target->posY;

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) + 8, AIM_Y(target), 0, -1);
            path_set_speed(luigi, FIXED(3.5));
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

    if (luigi->flags.arrived)
    {
        target->part->battleFlags.staysUp = 0;
        play_sound(SE_HIT, -1);
        HIT_TARGET(luigi, target,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES | HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(EFFECT_FIRE_HIT_BIG, target, 0, 0);
        HERO_PLAY_ONCE(luigi, LUIGI_FIRE_RUN, SPRITE_LUIGI_FIRE);

        self->state = fire_bros_missed_stop;
    }
}

void fire_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* Luigi swings his hammer at the ball. */
void fire_bros_ball_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_SWING, -1);
    HERO_PLAY_ONCE(luigi, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER);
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

    if (luigi->flags.arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        if (ACTOR_ACTIVE(self))
        {
            path_set_end(self, AIM_PX(target) - 10, -1);
            JUMP_ON_TOP(self, target, 32, FIXED(8));
        }

        self->sprite->oam.flipX = 1;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->work.press.waiting = 1;
        SET_TIMING_RESULT(self, TIMING_PENDING);

        self->state = fire_bros_ball_fly;
    }
}

/* The ball flies to the target; A starts the advanced form. Mario throws the next ball while this one is on
 * its way. */
void fire_bros_ball_fly(struct Actor *self)
{
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 perFrame;
    s32 slowStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;

    if (gWorld->mode.advance != ADVANCE_NONE)
    {
        perFrame = mario->motionStart;
        slowStart = perFrame * 2;
        pressStart = perFrame * 4;
        goOnFrom = pressStart;
        pressEnd = perFrame * 9;

        if (mario->progress < pressEnd)
            mario->flags.arrived = 0;

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(mario, slowStart, 30, mario, luigi, target);

            PRESS_WINDOW_SHOWN(mario, pressStart, pressEnd, mario, PRESS_KEY_A_OR_BOTH, A_BUTTON, 24, -24,
                               WORD_ADVANCE, 32, -32, mario, luigi, target);

            if (TIMING_RESULT(mario) == TIMING_PENDING)
            {
                PRESS_MISSED(mario, pressEnd, mario, PRESS_KEY_A_OR_BOTH, 32, -32, mario, luigi, target);
            }
        }

        result = TIMING_RESULT(mario);

        if (GOOD_PRESS_IN(result, mario, goOnFrom, pressEnd))
        {
            if (ACTOR_ACTIVE(self))
                self->state = fire_adv_ball_reach_mario;
            if (ACTOR_ACTIVE(mario))
                mario->state = fire_adv_start;
            return;
        }
    }

    if (mario->work.press.shots > 0 && step_reached(self, pressEnd) && self->work.press.waiting != 0)
    {
        self->work.press.waiting = 0;
        if (ACTOR_ACTIVE(mario))
            mario->state = fire_bros_throw;
    }

    if (!self->flags.arrived)
        return;

    play_sound(SE_HIT, -1);
    SET_HIT_STATUS(self, 40, FIXED(1));
    bro_attack_hit(self, target, 0, 0,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_FIRE | HIT_PIERCES |
                       HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    SPAWN_HIT_EFFECT_AT(EFFECT_FIRE_HIT, target, 0, 0);
    actor_release(self);

    if (mario->child != NULL)
        return;
    if (mario->work.press.shots > 0)
        return;

    target->part->battleFlags.staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    HERO_RETURN_HOME(luigi, FIXED(4));

    HERO_RETURN_HOME(mario, FIXED(4));
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

/* The ball floats up over Mario and joins the one that waits there: every second ball lets it grow by one
 * picture. */
void fire_adv_ball_join(struct Actor *self)
{
    struct Actor *node = &gWorld->slots[SLOT_MARIO]->body;
    u32 count;
    void (*next)(struct Actor *);

    self->posX = A_TENTH_NEARER(self->posX, node->posX);
    self->posY = A_TENTH_NEARER(self->posY, node->posY);
    self->posZ = A_TENTH_NEARER(self->posZ, PIXELS(80));
    if (self->baseZ + 128 < self->posZ)
        return;

    play_sound(SE_CHARGE_UP, -1);
    self->posZ -= PIXELS(3);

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

    if (is_even(count) || self->sprite->anim >= FIRE_BALL_BIGGEST)
    {
        if (ACTOR_ACTIVE(self))
            next = fire_adv_ball_rest;
        else
            return;
    }
    else
    {
        self->showFlags.shadow = DIV(count, 3);
        PLAY_ONCE(self, self->sprite->anim + 1);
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

    gWorld->mode.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
        SET_JUMP_ARC(mario, 20, FIXED(8));
    }

    HERO_ACT_ONCE(mario, HERO_JUMP);
    mario->sprite->oam.flipX = 1;
    self->state = fire_adv_land;
}

void fire_adv_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_LANDING, -1);
        HERO_STAND(luigi);
        HERO_STAND(mario);
        mario->sprite->oam.flipX = 1;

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
            mario->state = fire_adv_jump_on_luigi;
    }
    else
    {
        play_sound(SE_FIRE_BALL, -1);
        mario->work.press.shots--;

        spawned = actor_spawn_child(mario, SPRITE_FLAME, NULL);
        spawned->posX += PIXELS(14);
        spawned->posZ += PIXELS(16);
        spawned->flags.noShadow = 0;
        spawned->flags.ownDepth = 1;
        spawned->sprite->depth = mario->sprite->depth - 3;
        HERO_PLAY_LOOP(spawned, FIRE_BALL_FLY, SPRITE_FIRE_BALL);

        HERO_PLAY_ONCE(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE);
        self->sprite->oam.flipX = 0;
        HERO_PLAY_ONCE(luigi, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER);

        newest = mario->child;
        if (ACTOR_ACTIVE(newest))
        {
            path_set_end(newest, AIM_X(luigi) + 6, AIM_Y(luigi), 12, -1);
            SET_BALL_ARC(100, FIXED(4));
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
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;
    s32 pressStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;

    path_step(mario->child);
    perFrame = mario->child->motionStart;
    slowStart = pressEnd - perFrame * 24;
    goOnFrom = pressEnd - (perFrame * 12 - perFrame) * 2;
    pressStart = goOnFrom;
    pressEnd -= perFrame * 9;

    if (mario->child->progress < pressEnd)
        mario->child->flags.arrived = 0;

    if (TIMING_RESULT(mario->child) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario->child, slowStart, 50, mario, luigi, target);

        PRESS_WINDOW_BALL(mario->child, pressStart, pressEnd, mario, luigi, target,
                          battle_word_show(WORD_GOOD, luigi, 0, -40));

        if (TIMING_RESULT(mario->child) == TIMING_PENDING)
        {
            PRESS_MISSED_BALL(mario->child, pressEnd, mario, luigi, target,
                              battle_word_show(WORD_MISS, luigi, 0, -40));
        }
    }

    result = TIMING_RESULT(mario->child);

    if (GOOD_PRESS_IN(result, mario->child, goOnFrom, pressEnd))
    {
        if (luigi->work.press.stage <= 1)
        {
            luigi->work.press.stage++;
            battle_word_show(WORD_GOOD, luigi, 0, -40);
        }
        else
        {
            battle_word_show(WORD_GREAT, luigi, 0, -40);
        }

        mario->state = NULL;
        if (ACTOR_ACTIVE(mario->child))
            mario->child->state = fire_adv_ball_swing;
        return;
    }

    if (!mario->child->flags.arrived)
        return;

    play_sound(SE_BURNT, -1);
    PLAY(mario->child, FIRE_BALL_BURN);
    mario->child->flags.noShadow = 1;
    mario->child->sprite->flags.mode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    HERO_PLAY_ONCE(mario, MARIO_FIRE_CROUCH, SPRITE_MARIO_FIRE);
    HERO_PLAY_ONCE(luigi, LUIGI_FIRE_RUN_SMOKING, SPRITE_LUIGI_FIRE);

    self->state = fire_adv_missed_burn;
}

/* Luigi missed: the big ball falls down on Mario, who hits it on to the target. */
void fire_adv_missed_burn(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_CLASH, -1);
        HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);

        actor_release(mario->child);
        if (ACTOR_ACTIVE(mario->child))
        {
            path_set_end(mario->child, AIM_X(mario), AIM_Y(mario), (TO_PIXELS(mario->baseZ)) + 8, -1);
            path_set_accel(mario->child, 0, FIXED(0.4));
        }

        self->state = fire_adv_missed_fall;
    }
}

void fire_adv_missed_fall(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario->child);
    if (mario->child->flags.arrived)
    {
        play_sound(SE_FIRE_BALL, -1);
        HERO_PLAY_ONCE(mario, MARIO_FIRE_BURNT, SPRITE_MARIO_FIRE);
        if (ACTOR_ACTIVE(mario->child))
            mario->child->state = fire_adv_missed_ball_launch;
        self->state = fire_adv_missed_return;
    }
}

void fire_adv_missed_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (!mario->sprite->flags.animDone)
        return;
    if (mario->child != NULL)
        return;

    play_sound(SE_BRO_HURRY, -1);
    HERO_RETURN_HOME(luigi, FIXED(4));
    HERO_RETURN_HOME(mario, FIXED(4));
}

void fire_adv_missed_ball_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *child = mario->child;

    if (ACTOR_ACTIVE(child))
    {
        path_set_end(child, AIM_PX(target) - 8, -1);
        SET_BALL_ARC(32, FIXED(8));
    }

    self->state = fire_adv_missed_ball_hit;
}

void fire_adv_missed_ball_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario->child);
    if (mario->child->flags.arrived)
    {
        target->part->battleFlags.staysUp = 0;
        play_sound(SE_BUMP, -1);
        mario->child->statusArg.value = 70;
        mario->child->statusExtra = FIXED(1);
        bro_attack_hit(mario->child, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_FIRE | HIT_PIERCES |
                           HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);

        mario->child->count++;
        SPAWN_HIT_EFFECT_AT(EFFECT_FIRE_HIT_BIG, target, 0, 0);

        self->state = fire_adv_missed_ball_end;
    }
}

void fire_adv_ball_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_SWING, -1);
    HERO_PLAY_ONCE(luigi, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER);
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

    if (luigi->flags.arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        if (ACTOR_ACTIVE(self))
        {
            path_set_end(self, AIM_PX(target) - 10, -1);
            JUMP_ON_TOP(self, target, 32, FIXED(8));
        }

        self->sprite->oam.flipX = 1;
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
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;
    perFrame = mario->motionStart;
    slowStart = perFrame * 2;
    pressStart = perFrame * 4;
    goOnFrom = pressStart;
    pressEnd = perFrame * 9;

    TIMED_PRESS(mario, slowStart, 30, pressStart, pressEnd, mario, A_BUTTON, 24, -24, WORD_GOOD, 32, -32,
                mario, luigi, target);
    result = TIMING_RESULT(mario);

    if (GOOD_PRESS_IN(result, mario, goOnFrom, pressEnd))
    {
        if (ACTOR_ACTIVE(self))
            self->state = fire_adv_ball_reach_mario;
        if (ACTOR_ACTIVE(mario))
            mario->state = fire_adv_start;
        return;
    }

    if (step_reached(self, pressEnd) && self->work.press.waiting != 0)
    {
        self->work.press.waiting = 0;
        if (ACTOR_ACTIVE(mario))
            mario->state = fire_adv_throw;
    }

    if (!self->flags.arrived)
        return;

    play_sound(SE_HIT, -1);
    SET_HIT_STATUS(self, 40, FIXED(1));
    bro_attack_hit(self, target, 0, 0,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_FIRE | HIT_PIERCES |
                       HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    SPAWN_HIT_EFFECT_AT(EFFECT_FIRE_HIT, target, 0, 0);

    self->state = fire_bros_ball_end;
}

/* All balls are up: Mario jumps off Luigi's head up to the big ball. */
void fire_adv_jump_on_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_BRO_JUMP, -1);
    HERO_ACT_ONCE(mario, HERO_JUMP);
    mario->sprite->oam.flipX = 1;

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(luigi) - 20, -1);
        JUMP_ON_TOP(mario, luigi, 2, FIXED(5));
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
    if (zA < mario->baseZ && zA < luigi->posZ + PIXELS(squashHeight))
        luigi->sprite->scaleY = DIV(zA, squashHeight);

    if (mario->flags.arrived)
    {
        play_sound(SE_BRO_JUMP, -1);
        mario->sprite->oam.flipX = 0;

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario->child) - 20, AIM_Y(mario->child), TO_PIXELS(mario->child->baseZ),
                         -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->child->baseZ) + 2, FIXED(5));
        }

        HERO_PLAY_ONCE(mario, MARIO_FIRE_LEAN_BACK, SPRITE_MARIO_FIRE);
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
    s32 pressStart;
    s32 perFrame;
    s32 slowStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);

    SPRING_BACK(luigi, 16);

    perFrame = mario->motionStart;
    slowStart = -(perFrame << 2) + PATH_END;
    pressStart = PATH_END;
    pressEnd = pressStart + perFrame * 8;

    TIMED_PRESS(mario, slowStart, 40, pressStart, pressEnd, mario, A_BUTTON, 32, 0, WORD_GREAT, 46, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(mario, pressStart, pressEnd, fire_adv_good_strike)

    if (step_reached(mario, pressStart) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_LOOP(mario, MARIO_FIRE_WIND_UP, SPRITE_MARIO_FIRE);
    }

    if (!mario->flags.arrived)
        return;

    play_sound(SE_WIND_UP, -1);
    child = mario->child;
    if (ACTOR_ACTIVE(child))
        child->state = fire_adv_weak_ball_drop;

    HERO_PLAY_LOOP(mario, MARIO_FIRE_SLAP, SPRITE_MARIO_FIRE);
    self->state = fire_adv_weak_hang;
}

void fire_adv_weak_hang(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, FIXED(0.4));
        }

        HERO_PLAY_ONCE(mario, MARIO_FIRE_MISS, SPRITE_MARIO_FIRE);
        self->state = fire_adv_weak_fall;
    }
}

void fire_adv_weak_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_accel_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        HERO_PLAY_LOOP(mario, MARIO_FIRE_MISS_FALL, SPRITE_MARIO_FIRE);
        self->state = (void(*))fire_adv_weak_return;
    }
}

void fire_adv_weak_return(void)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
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
        midX = (TO_PIXELS(target->baseX + self->baseX) + target->ofsX) / 2;
        path_set_end(self, midX, (TO_PIXELS(target->baseY + self->baseY) + target->ofsY) / 2, 0, -1);
        SET_JUMP_ARC(self, TO_PIXELS(self->baseZ) + 2, FIXED(3));
    }

    self->state = fire_adv_weak_ball_bounce;
}

void fire_adv_weak_ball_bounce(struct Actor *self)
{
    struct Actor *target = self->target;

    path_step(self);
    if (self->flags.arrived)
    {
        play_sound(SE_FIRE_BALL, -1);

        if (ACTOR_ACTIVE(self))
        {
            s32 clearance;

            path_set_end(self, (TO_PIXELS(target->baseX + self->baseX) + target->ofsX) / 2,
                         (TO_PIXELS(target->baseY + self->baseY) + target->ofsY) / 2, 0, -1);
            clearance = (80 - (TO_PIXELS(target->posZ) + target->ofsZ)) / 2;
            JUMP_ON_TOP(self, target, clearance, FIXED(5));
        }

        self->state = fire_adv_weak_ball_hit;
    }
}

void fire_adv_weak_ball_hit(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    path_step(self);
    if (self->flags.arrived)
    {
        target->part->battleFlags.staysUp = 0;
        play_sound(SE_BUMP, -1);
        SET_HIT_STATUS(self, 25, FIXED(1));
        bro_attack_hit(self, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_FIRE | HIT_PIERCES |
                           HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;

        if (target->part->hp > 0 || target->part->battleFlags.staysUp)
        {
            switch (self->sprite->anim - 3)
            {
            case 0:
            case 2:
            case 4:
            case 6:
            case 8:
                SPAWN_EFFECT_AT(EFFECT_FIRE_HIT_BIG, target, 0, 0);
                break;
            default:
                SPAWN_EFFECT_AT(0, target, 0, 0);
                break;
            }
        }

        if (ACTOR_ACTIVE(self))
            self->state = fire_bros_ball_end;
    }
}

void fire_adv_good_strike(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *childBody;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    play_sound(SE_ENEMY_SHOOT, -1);
    childBody = mario->child;
    if (ACTOR_ACTIVE(childBody))
        childBody->state = fire_adv_good_ball_launch;

    HERO_PLAY_LOOP(mario, MARIO_FIRE_SLAP, SPRITE_MARIO_FIRE);
    self->state = fire_adv_good_hang;
}

void fire_adv_good_hang(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
            path_set_accel(mario, 0, FIXED(0.4));
        }

        HERO_PLAY_ONCE(mario, MARIO_FIRE_HANG, SPRITE_MARIO_FIRE);
        self->state = fire_adv_good_fall;
    }
}

void fire_adv_good_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_accel_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_LANDING, -1);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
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

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void fire_adv_good_ball_launch(struct Actor *self)
{
    struct Actor *target = self->target;

    switch (self->sprite->anim)
    {
    case 3:
        effect_spawn_at(EFFECT_FIRE_RING, POS_PX(self), self);
        break;
    case 5:
        effect_spawn_at(EFFECT_FIRE_RING, POS_PX(self), self);
        break;
    case 7:
        effect_spawn_at(EFFECT_FIRE_RING, POS_PX(self), self);
        break;
    case 9:
        effect_spawn_at(EFFECT_FIRE_RING, POS_PX(self), self);
        break;
    case 11:
        effect_spawn_at(EFFECT_FIRE_RING, POS_PX(self), self);
        break;
    default:
        effect_spawn_at(EFFECT_NONE, POS_PX(self), self);
        break;
    }

    if (ACTOR_ACTIVE(self))
    {
        path_set_end(self, AIM_X(target) - 8, AIM_Y(target), AIM_Z(target) - 8, -1);
        path_set_accel(self, FIXED(5), FIXED(0.2));
    }

    self->state = fire_adv_good_ball_hit;
}

void fire_adv_good_ball_hit(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    path_accel_step(self);
    if (self->flags.arrived)
    {
        target->part->battleFlags.staysUp = 0;
        play_sound(SE_FLARE, -1);
        SET_HIT_STATUS(self, 95, FIXED(1));
        bro_attack_hit(self, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_FIRE | HIT_PIERCES |
                           HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;

        if (target->part->hp > 0 || target->part->battleFlags.staysUp)
        {
            switch (self->sprite->anim)
            {
            case 3:
                SPAWN_EFFECT_AT(EFFECT_BURNING_BRO_HIT, target, 0, 0);
                break;
            case 5:
                SPAWN_EFFECT_AT(EFFECT_BURNING_BRO_HIT_2, target, 0, 0);
                break;
            case 7:
                SPAWN_EFFECT_AT(EFFECT_BURNING_BRO_HIT_3, target, 0, 0);
                break;
            case 9:
                SPAWN_EFFECT_AT(EFFECT_BURNING_BRO_HIT_4, target, 0, 0);
                break;
            case 11:
                SPAWN_EFFECT_AT(EFFECT_BURNING_BRO_HIT_5, target, 0, 0);
                break;
            default:
                SPAWN_EFFECT_AT(0, target, 0, 0);
                break;
            }
        }

        if (ACTOR_ACTIVE(self))
            self->state = fire_bros_ball_end;
    }
}

/* ==========================================================================
 * Short steps of both forms
 * ========================================================================== */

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
    if (self->flags.arrived)
        self->state = NULL;
}

void fire_adv_ball_grown(struct Actor *self)
{
    struct Sprite *sprite;

    sprite = self->sprite;
    if (sprite->flags.animDone)
    {
        PLAY_LOOP(self, sprite->anim + 1);
        self->state = NULL;
    }
}

void fire_adv_ball_reach_mario(struct Actor *self)
{
    struct Actor *mario;
    s32 ax;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    ax = mario->posX;
    if (self->posX < ax - PIXELS(8) ||
        (mario->posZ + PIXELS(mario->ofsZ) < self->posZ && ax + PIXELS(8) < self->posX))
    {
        path_step(self);
        return;
    }

    play_sound(SE_FIRE_BALL, -1);
    self->state = fire_adv_ball_join;
}

void fire_bros_missed_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        actor_release(mario->child);
        play_sound(SE_ENEMY_DIG, -1);
        HERO_PLAY_ONCE(luigi, ONLY_ACTION, SPRITE_LUIGI_BURNT);
        self->state = fire_bros_missed_return;
    }
}

void fire_bros_unloaded_stop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        actor_release(mario->child);
        play_sound(SE_ENEMY_DIG, -1);
        HERO_PLAY_ONCE(luigi, ONLY_ACTION, SPRITE_LUIGI_BURNT);
        self->state = fire_bros_unloaded_return;
    }
}

void fire_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        HERO_STAND(mario);
        self->state = fire_bros_wait_luigi;
    }
}
