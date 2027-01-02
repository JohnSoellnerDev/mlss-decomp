/* Fire Bros. (gMarioBrosAttacks[6]): Mario loads fireballs by mashing A and throws them to Luigi, who hammers
 * them at the target (B); without any, or when Luigi misses, his backside catches fire and he runs into the
 * target. In the advanced form Mario stands behind the target, catches the balls Luigi hits (A) and throws
 * them back, so that they pile up to one big ball, which he hammers down on the target (A). Mario's child
 * is the newest ball; the *_ball_* states belong to a ball (self), the others to Mario. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/fire_bros.h"
#include "struct/sound_ids.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define EFFECT_FIRE_RING 0x3002 /* behind the big fire ball */

/* The fire ball that the others join */
enum JoinedBallWork
{
    JOINED_BALLS /* how many balls are in it */
};

static void fire_bros_line_up(Actor *self);
static void fire_bros_mario_arrive(Actor *self);
static void fire_bros_wait_luigi(Actor *self);
static void fire_bros_light(Actor *self);
static void fire_bros_get_ready(Actor *self);
static void fire_bros_load(Actor *self);
static void fire_bros_unloaded_hop(Actor *self);

static void fire_bros_unloaded_catch(Actor *self);
static void fire_bros_unloaded_burn(Actor *self);
static void fire_bros_unloaded_run(Actor *self);
static void fire_bros_unloaded_hit(Actor *self);
static void fire_bros_unloaded_stop(Actor *self);
static void fire_bros_unloaded_return(Actor *self);
static void fire_bros_throw(Actor *self);
static void fire_bros_strike(Actor *self);

static void fire_bros_missed_burn(Actor *self);
static void fire_bros_missed_run(Actor *self);
static void fire_bros_missed_hit(Actor *self);
static void fire_bros_missed_stop(Actor *self);
static void fire_bros_missed_return(Actor *self);
static void fire_bros_ball_swing(Actor *self);
static void fire_bros_ball_launch(Actor *self);
static void fire_bros_ball_fly(Actor *self);

static void fire_adv_ball_reach_mario(Actor *self);
static void fire_adv_ball_join(Actor *self);
static void fire_adv_ball_rest(Actor *self);
static void fire_adv_ball_grown(Actor *self);
static void fire_adv_ball_rest_wait(Actor *self);
static void fire_adv_start(Actor *self);
static void fire_adv_land(Actor *self);
static void fire_adv_throw(Actor *self);

static void fire_adv_strike(Actor *self);
static void fire_adv_missed_burn(Actor *self);
static void fire_adv_missed_fall(Actor *self);
static void fire_adv_missed_return(Actor *self);
static void fire_adv_missed_ball_launch(Actor *self);
static void fire_adv_missed_ball_hit(Actor *self);
static void fire_adv_missed_ball_end(Actor *self);
static void fire_adv_ball_swing(Actor *self);
static void fire_adv_ball_launch(Actor *self);
static void fire_adv_ball_fly(Actor *self);

static void fire_bros_ball_end(Actor *self);
static void fire_adv_jump_on_luigi(Actor *self);
static void fire_adv_jump_to_ball(Actor *self);
static void fire_adv_final_swing(Actor *self);
static void fire_adv_weak_hang(Actor *self);
static void fire_adv_weak_fall(Actor *self);
static void fire_adv_weak_return(Actor *self);
static void fire_adv_weak_ball_drop(Actor *self);

static void fire_adv_weak_ball_bounce(Actor *self);
static void fire_adv_weak_ball_hit(Actor *self);
static void fire_adv_good_strike(Actor *self);
static void fire_adv_good_hang(Actor *self);
static void fire_adv_good_fall(Actor *self);
static void fire_adv_good_return(Actor *self);
static void fire_adv_good_ball_launch(Actor *self);
static void fire_adv_good_ball_hit(Actor *self);

/* ==========================================================================
 * Starting the attack: the bros line up
 * ========================================================================== */

/* The first state of Fire Bros. */
bool fire_bros_start(Actor *self)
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
    self->state = fire_bros_line_up;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

/* Luigi and Mario walk to the target. The advanced form is known or hinted from what Mario has learned. */
static void fire_bros_line_up(Actor *self)
{
    gWorld->brosMove = BROS_FIRE;
    gWorld->advance =
        (gParty->bros[PARTY_MARIO].hintHand & 1) + (gParty->bros[PARTY_MARIO].advancedHand & 1) * 2;

    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    play_sound(SE_BRO_HURRY, -1);

    if (IN_PLAY(luigi))
    {
        luigi->set_end_on_screen(12, 100, 0);
        path_set_speed(luigi, Q8(2.0));
    }

    /* Luigi walks to the height of the target */
    luigi->targetY = ((target->baseY / ONE_PIXEL) << 16) | ((luigi->baseY / ONE_PIXEL) & 0xFFFF);
    HERO_WALK(luigi);
    luigi->walk_to_end();

    if (IN_PLAY(mario))
    {
        mario->set_end_on_screen(80, 100, 0);
        path_set_speed(mario, Q8(2.0));
    }

    /* Mario walks to the same height */
    mario->targetY = ((target->baseY / ONE_PIXEL) << 16) | ((mario->baseY / ONE_PIXEL) & 0xFFFF);
    HERO_WALK(mario);
    self->state = fire_bros_mario_arrive;
}

static void fire_bros_mario_arrive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        HERO_STAND_STILL(mario);
        self->state = fire_bros_wait_luigi;
    }
}

static void fire_bros_wait_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        mario->path_start(16);
        self->state = fire_bros_light;
    }
}

static void fire_bros_light(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(mario, MARIO_FIRE_RAISE_HAND, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);

        Actor *child = actor_spawn_child(mario, SPRITE_FLAME, NULL);
        child->noShadow = 1;
        child->ownDepth = 1;
        child->sprite->depth = mario->sprite->depth + 3;
        child->pos.x += 14 * ONE_PIXEL;
        child->pos.z += 16 * ONE_PIXEL;
        self->state = fire_bros_get_ready;
    }
}

static void fire_bros_get_ready(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_FIRE_READY, -1);
        HERO_PLAY(mario, MARIO_FIRE_HOLD, SPRITE_MARIO_FIRE, ANIM_LOOP);
        mario->path_start(80);

        sprite_set_action(mario->child, HAND_LIGHT_FULL, SAME_SPRITE, 0);
        mario->child->sprite->endMode = ANIM_LOOP;
        mario->work[PRESS_HITS] = 0;
        mario->work[PRESS_SHOTS] = 0;
        mario->timing &= 0xFFF;
        self->state = fire_bros_load;
    }
}

/* ==========================================================================
 * Loading the fire balls, and the empty hand
 * ========================================================================== */

/* Each press of A counts, but the balls it loads get ever more expensive. */
static void fire_bros_load(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressStart = 0;
    s32 pressEnd = PATH_END;
    path_advance_flagged(mario);

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* the picture slows down, and the background dims */
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window before a run of presses: the first one only counts as a hit, and the button stays on the
         * screen */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 30, 0, BUTTON_MASH);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            /* the window is over without A: a miss */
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
                    }
                }
            }
        }
    }

    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result == TIMING_HIT)
    {
        s32 n = mario->work[PRESS_HITS]++;
        s32 limit;

        /* the number of balls depends on the level and on the presses so far */
        if (gWorld->brosLevel == 0)
            limit = 8 - DIV(112, n + 15);
        else if (gWorld->brosLevel == 1)
            limit = 20 - DIV(400, n + 21);
        else
            limit = 30 - DIV(900, n + 31);

        /* a ball is added while the level allows more */
        if (mario->work[PRESS_SHOTS] < limit)
        {
            mario->work[PRESS_SHOTS]++;
            battle_word_show(WORD_OK, mario, 0, -32);
        }

        mario->timing &= 0xFFF;
    }

    if (mario->arrived)
    {
        body_speed_slow(mario, luigi, target, 100);
        bros_undim_background();
        hero_hide_button(mario);

        /* with balls loaded, Mario throws them */
        if (mario->work[PRESS_SHOTS] > 0)
        {
            luigi->work[PRESS_STAGE] = 0;
            actor_release(mario->child);
            if (IN_PLAY(mario))
                mario->state = fire_bros_throw;
        }
        else
        {
            /* no ball loaded: the flame is taken, and hops over to Luigi */
            play_sound(SE_TAKE_HOLD, -1);
            HERO_PLAY(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
            sprite_set_action(mario->child, FIRE_BALL_FLY, SPRITE_FIRE_BALL, 0);
            mario->child->noShadow = 0;
            mario->child->sprite->endMode = ANIM_LOOP;

            if (IN_PLAY(mario->child))
            {
                /* the aim is shifted toward Luigi */
                s32 dx = (luigi->pos.x - mario->pos.x) / 0x200;

                path_set_end(mario->child, mario->aim_x() + dx, mario->aim_y(), 0, -1);
                mario->child->set_peak(40);
                path_set_jump_speed(mario->child, Q8(5.0));
            }

            self->state = fire_bros_unloaded_hop;
        }
    }
}

/* No ball: the flame hops over to Luigi and sets him on fire. */
static void fire_bros_unloaded_hop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario->child);

    if (mario->child->arrived)
    {
        play_sound(SE_FIRE_BALL, -1);
        HERO_JUMP_TO(mario->child, luigi->aim_x() + 6, luigi->aim_y(), 12, 40, Q8(5.0));
        self->state = fire_bros_unloaded_catch;
    }
}

static void fire_bros_unloaded_catch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario->child);

    if (mario->child->arrived)
    {
        sprite_set_action(mario->child, FIRE_BALL_BURN, SAME_SPRITE, 0);
        mario->child->noShadow = 0;
        mario->child->sprite->endMode = ANIM_LOOP;
        mario->child->drawDepth = luigi->drawDepth - 1;

        play_sound(SE_LUIGI_YELP, -1);
        HERO_PLAY(luigi, LUIGI_FIRE_NOTICE, SPRITE_LUIGI_FIRE, ANIM_LOOP);
        luigi->path_start(30);
        self->state = fire_bros_unloaded_burn;
    }
}

static void fire_bros_unloaded_burn(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_DIVE, -1);
        HERO_PLAY(luigi, LUIGI_FIRE_PANIC, SPRITE_LUIGI_FIRE, ANIM_LOOP);

        if (IN_PLAY(luigi))
        {
            s32 offsetY = luigi->sprite->y;

            luigi->set_end_on_screen(-16, offsetY, 0);
            path_set_speed(luigi, Q8(3.5));
        }

        self->state = fire_bros_unloaded_run;
    }
}

static void fire_bros_unloaded_run(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);
    mario->child->pos.x += luigi->pos.x - luigi->baseX;

    if (luigi->arrived)
    {
        HERO_PLAY(mario, MARIO_FIRE_LOOK_ROUND, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
        luigi->pos.x += 270 * ONE_PIXEL;
        luigi->baseX = luigi->pos.x;
        luigi->baseY = luigi->pos.y = target->pos.y;

        mario->child->pos.x += 270 * ONE_PIXEL;
        mario->child->pos.y = target->pos.y;
        HERO_GO_TO(luigi, target->aim_x() + 8, target->aim_y(), 0, Q8(3.5));
        self->state = fire_bros_unloaded_hit;
    }
}

/* Luigi, who is on fire, hits the target and then runs on. */
static void fire_bros_unloaded_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    /* the flame moves along with Luigi */
    path_step(luigi);
    mario->child->pos.x += luigi->pos.x - luigi->baseX;

    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(FIRE_HIT_UNLOADED) | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        luigi->pos.count++;

        /* the fire hit shows if the target is still there */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_FIRE_HIT_BIG, target->aim_x(), target->aim_y(), 0, target);
        }

        /* Luigi runs on */
        HERO_PLAY(luigi, LUIGI_FIRE_RUN, SPRITE_LUIGI_FIRE, ANIM_HOLD_LAST);
        self->state = fire_bros_unloaded_stop;
    }
}

static void fire_bros_unloaded_stop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        actor_release(mario->child);
        play_sound(SE_DIG, -1);
        HERO_PLAY(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_FORWARDS, ANIM_HOLD_LAST);
        self->state = fire_bros_unloaded_return;
    }
}

static void fire_bros_unloaded_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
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

/* ==========================================================================
 * Throwing the fire ball at the target
 * ========================================================================== */

static void fire_bros_throw(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    self->target->part->staysUp = 1;
    mario->work[PRESS_SHOTS]--;

    Actor *child = actor_spawn_child(mario, 0, NULL);
    child->drawDepth = mario->drawDepth + 1;
    child->pos.x += 14 * ONE_PIXEL;
    child->pos.z += 16 * ONE_PIXEL;
    child->noShadow = 0;
    child->ownDepth = 1;
    child->sprite->depth = mario->sprite->depth - 3;

    play_sound(SE_FIRE_BALL, -1);
    HERO_PLAY(child, FIRE_BALL_FLY, SPRITE_FIRE_BALL, ANIM_LOOP);
    HERO_PLAY(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, ANIM_HOLD_LAST);

    HERO_JUMP_TO(mario->child, luigi->aim_x() + 6, luigi->aim_y(), 12, 100, Q8(4.0));
    mario->child->timing &= 0xFFF;
    self->state = fire_bros_strike;
}

/* Mario's fire ball comes in: B in time, Luigi swings his hammer at it; a miss lets it burn. */
static void fire_bros_strike(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    /* B counts from 22 steps before the end of the way to 9 before it; the slow motion starts 24 before */
    path_step(mario->child);
    s32 perFrame = mario->child->motionStart;
    s32 slowStart = pressEnd + perFrame * -24;
    s32 goOnFrom = pressEnd - (perFrame * 12 - perFrame) * 2;
    s32 pressStart = goOnFrom;
    pressEnd += perFrame * -9;
    if (mario->child->progress < pressEnd)
        mario->child->arrived = 0;

    if (mario->child->timing >> 12 == TIMING_PENDING)
    {
        if (mario->child->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the B button shows for Luigi in the window */
        if (mario->child->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, -40, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->child->timing &= 0xFFF;
                mario->child->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->child->timing >> 12 == TIMING_PENDING)
        {
            /* the window is over: a miss */
            if (mario->child->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                mario->child->timing &= 0xFFF;
                mario->child->timing |= TIMING_MISSED << 12;
                body_speed_slow(mario, luigi, target, 100);
                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (mario->child->progress <= pressEnd && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->child->timing &= 0xFFF;
                    mario->child->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                    hero_hide_button(luigi);
                }
            }
        }
    }

    s32 result = mario->child->timing >> 12;

    /* B in time: Luigi swings his hammer at the ball */
    if (result != TIMING_PENDING && mario->child->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
    {
        /* the first two hits say GOOD, the later ones GREAT */
        if (luigi->work[PRESS_STAGE] <= 1)
        {
            luigi->work[PRESS_STAGE]++;
            battle_word_show(WORD_GOOD, luigi, 0, -40);
        }
        else
        {
            battle_word_show(WORD_GREAT, luigi, 0, -40);
        }

        mario->state = NULL;
        if (IN_PLAY(mario->child))
            mario->child->state = fire_bros_ball_swing;

        return;
    }

    if (!mario->child->arrived)
        return;

    sprite_set_action(mario->child, FIRE_BALL_BURN, SAME_SPRITE, 0);
    mario->child->noShadow = 1;
    mario->child->sprite->endMode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;

    /* the ball burns out; Luigi notices the fire */
    play_sound(SE_LUIGI_YELP, -1);
    HERO_PLAY(luigi, LUIGI_FIRE_NOTICE, SPRITE_LUIGI_FIRE, ANIM_LOOP);
    luigi->path_start(30);
    self->state = fire_bros_missed_burn;
}

static void fire_bros_missed_burn(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_DIVE, -1);
        HERO_PLAY(luigi, LUIGI_FIRE_PANIC, SPRITE_LUIGI_FIRE, ANIM_LOOP);

        if (IN_PLAY(luigi))
        {
            luigi->set_end_on_screen(-16, luigi->pos.y / ONE_PIXEL, 0);
            path_set_speed(luigi, Q8(3.5));
        }

        self->state = fire_bros_missed_run;
    }
}

static void fire_bros_missed_run(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);
    mario->child->pos.x += luigi->pos.x - luigi->baseX;

    if (luigi->arrived)
    {
        HERO_PLAY(mario, MARIO_FIRE_LOOK_ROUND, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
        luigi->pos.x += 270 * ONE_PIXEL;
        luigi->baseX = luigi->pos.x;
        luigi->baseY = luigi->pos.y = target->pos.y;

        mario->child->pos.x += 270 * ONE_PIXEL;
        mario->child->pos.y = target->pos.y;
        HERO_GO_TO(luigi, target->aim_x() + 8, target->aim_y(), 0, Q8(3.5));
        self->state = fire_bros_missed_hit;
    }
}

/* Luigi hits the target with his fire hand after the missed ball, and runs on. */
static void fire_bros_missed_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    /* the flame moves along with Luigi */
    path_step(luigi);
    mario->child->pos.x += luigi->pos.x - luigi->baseX;

    if (luigi->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_HIT, -1);

        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(FIRE_HIT_MISSED) | HIT_PIERCES |
                           HIT_POPUP_ON_GROUND);
        luigi->pos.count++;

        /* the fire hit shows if the target is still there */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_FIRE_HIT_BIG, target->aim_x(), target->aim_y(), 0, target);
        }

        /* Luigi runs on */
        HERO_PLAY(luigi, LUIGI_FIRE_RUN, SPRITE_LUIGI_FIRE, ANIM_HOLD_LAST);
        self->state = fire_bros_missed_stop;
    }
}

static void fire_bros_missed_stop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        actor_release(mario->child);
        play_sound(SE_DIG, -1);
        HERO_PLAY(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_FORWARDS, ANIM_HOLD_LAST);
        self->state = fire_bros_missed_return;
    }
}

static void fire_bros_missed_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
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

/* ==========================================================================
 * Luigi's swing sends the ball to the target
 * ========================================================================== */

/* Luigi swings his hammer at the ball. */
static void fire_bros_ball_swing(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_SWING, -1);
    HERO_PLAY(luigi, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, ANIM_HOLD_LAST);
    luigi->path_start(8);
    self->state = fire_bros_ball_launch;
}

/* Luigi's hammer sends the ball up and over the target. */
static void fire_bros_ball_launch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(self);

    /* when Luigi reaches the ball, he hits it */
    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        /* the ball's path goes over the target, as a jump */
        if (IN_PLAY(self))
        {
            path_set_end(self, target->aim_x(), target->aim_y(), target->aim_z() - 10, -1);
            self->jump_over(target, 32);
            path_set_jump_speed(self, Q8(8.0));
        }

        self->sprite->flipX = 1;
        mario->timing &= 0xFFF;
        self->work[PRESS_WAITING] = 1;
        self->timing &= 0xFFF;
        self->state = fire_bros_ball_fly;
    }
}

/* The ball flies to the target; A starts the advanced form. Mario throws the next ball while this one is on
 * its way. */
static void fire_bros_ball_fly(Actor *self)
{
    s32 pressStart;
    s32 goOnFrom;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    /* Mario takes the ball's timing, so his window follows the ball */
    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;

    /* with the advanced form known or hinted, A starts it in the window */
    if (gWorld->advance != ADVANCE_NONE)
    {
        s32 perFrame = mario->motionStart;
        s32 slowStart = perFrame * 2;

        /* A counts from the 4th to the 9th step of the way; the slow motion starts at step 2 */
        pressStart = perFrame * 4;
        goOnFrom = pressStart;
        pressEnd = perFrame * 9;
        if (mario->progress < pressEnd)
            mario->arrived = 0;

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(slowStart))
            {
                body_speed_slow(mario, luigi, target, 30);
                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            /* the button for A, or for A and B together, shows */
            if (mario->step_in_window(pressStart, pressEnd))
            {
                hero_show_button(mario, PRESS_KEY_A_OR_BOTH, 24, -24, BUTTON_TAP);

                /* A in time: ADVANCE shows over Mario */
                if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, mario, 32, -32);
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

            if (mario->timing >> 12 == TIMING_PENDING)
            {
                /* the window is over without A: a miss */
                if (mario->step_reached(pressEnd))
                {
                    gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (mario->progress <= pressEnd)
                {
                    if ((gSys.keys[KEY_SLOT_GAME].pressed & PRESS_KEY_A_OR_BOTH) ||
                        (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
                    {
                        gWorld->pressDone |= PRESS_KEY_A_OR_BOTH;

                        if ((gWorld->pressOpen & ~PRESS_KEY_A_OR_BOTH) == 0)
                        {
                            mario->timing &= 0xFFF;
                            mario->timing |= TIMING_MISSED << 12;
                            body_speed_slow(mario, luigi, target, 100);

                            bros_undim_background();
                            hero_hide_button(mario);
                            battle_word_show(WORD_MISS, mario, 32, -32);
                        }
                    }
                }
            }
        }

        s32 result = mario->timing >> 12;

        /* A in time: the advanced form starts */
        if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
        {
            if (IN_PLAY(self))
                self->state = fire_adv_ball_reach_mario;
            if (IN_PLAY(mario))
                mario->state = fire_adv_start;

            return;
        }
    }

    /* more balls are loaded: Mario throws the next one */
    if (mario->work[PRESS_SHOTS] > 0 && self->step_reached(pressEnd) && self->work[PRESS_WAITING] != 0)
    {
        self->work[PRESS_WAITING] = 0;
        if (IN_PLAY(mario))
            mario->state = fire_bros_throw;
    }

    if (!self->arrived)
        return;

    /* the ball hits the target */
    play_sound(SE_HIT, -1);
    self->statusArg = 40;
    self->statusExtra = Q8(1.0);
    bro_attack_hit(self, target, 0, 0,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(FIRE_HIT_BALL) | HIT_FIRE |
                       HIT_PIERCES | HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->pos.count++;

    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_FIRE_HIT, target->aim_x(), target->aim_y(), 0, target);
    }

    /* the ball is used up */
    actor_release(self);
    if (mario->child != NULL)
        return;

    /* more balls to come: the bros stay on the field */
    if (mario->work[PRESS_SHOTS] > 0)
        return;

    /* the last ball: the target comes down and the bros go home */
    target->part->staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    /* the bros walk home */
    HERO_GO_HOME(luigi, Q8(4.0));
    HERO_WALK(luigi);
    luigi->walk_to_end();

    HERO_GO_HOME(mario, Q8(4.0));
    HERO_WALK(mario);
    mario->walk_to_end();
}

/* ==========================================================================
 * Advanced form: the balls join over Mario
 * ========================================================================== */

static void fire_adv_ball_reach_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 ax = mario->pos.x;

    if (self->pos.x < ax - 8 * ONE_PIXEL ||
        (mario->pos.z + mario->ofsZ * ONE_PIXEL < self->pos.z && ax + 8 * ONE_PIXEL < self->pos.x))
    {
        path_step(self);
        return;
    }

    play_sound(SE_FIRE_BALL, -1);
    self->state = fire_adv_ball_join;
}

/* The ball floats up over Mario and joins the one that waits there: every second ball lets it grow by one
 * picture. */
static void fire_adv_ball_join(Actor *self)
{
    Actor *node = &gWorld->slots[SLOT_MARIO]->body;
    void (*next)(Actor *);

    /* the ball moves a little closer to Mario each frame */
    self->pos.x = (self->pos.x * 230 + node->pos.x * 26) / 256;
    self->pos.y = (self->pos.y * 230 + node->pos.y * 26) / 256;
    self->pos.z = (self->pos.z * 230 + 80 * ONE_PIXEL * 26) / 256;
    if (self->baseZ + 128 < self->pos.z)
        return;

    /* the ball has reached its place: the charge sound */
    play_sound(SE_CHARGE_UP, -1);
    self->pos.z -= 3 * ONE_PIXEL;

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
        self->work[JOINED_BALLS] = 0;
    }

    /* one more ball joins the count */
    self->work[JOINED_BALLS]++;

    /* every second ball grows the picture, up to the biggest */
    if (!(self->work[JOINED_BALLS] & 1) || self->sprite->anim >= FIRE_BALL_BIGGEST)
    {
        if (IN_PLAY(self))
            next = fire_adv_ball_rest;
        else
            return;
    }
    else
    {
        /* the picture grows by one size, and the shadow with it */
        self->shadow = DIV(self->work[JOINED_BALLS], 3);
        sprite_set_action(self, self->sprite->anim + 1, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
        next = fire_adv_ball_grown;
    }

    self->state = next;
}

static void fire_adv_ball_rest(Actor *self)
{
    self->path_start(8);
    self->state = fire_adv_ball_rest_wait;
}

static void fire_adv_ball_grown(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, self->sprite->anim + 1, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_LOOP;
        self->state = NULL;
    }
}

static void fire_adv_ball_rest_wait(Actor *self)
{
    path_advance_flagged(self);
    if (self->arrived)
        self->state = NULL;
}

static void fire_adv_start(Actor *self)
{
    gWorld->advance = ADVANCE_RUNNING;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    HERO_JUMP_TO(mario, mario->aim_x(), mario->aim_y(), 0, 20, Q8(8.0));

    HERO_ACT(mario, HERO_JUMP);
    mario->sprite->flipX = 1;
    self->state = fire_adv_land;
}

static void fire_adv_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_LANDING, -1);
        HERO_STAND_STILL(luigi);
        HERO_STAND_STILL(mario);
        mario->sprite->flipX = 1;
        self->state = fire_adv_throw;
    }
}

/* ==========================================================================
 * Advanced form: Mario throws the big ball
 * ========================================================================== */

/* Mario throws the next ball; when no ball is left, he jumps from Luigi's head. */
static void fire_adv_throw(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work[PRESS_SHOTS] <= 0)
    {
        if (mario->child->state == NULL && IN_PLAY(mario))
            mario->state = fire_adv_jump_on_luigi;
    }
    else
    {
        /* a ball is thrown: a flame is spawned in Mario's hand */
        play_sound(SE_FIRE_BALL, -1);
        mario->work[PRESS_SHOTS]--;

        Actor *spawned = actor_spawn_child(mario, SPRITE_FLAME, NULL);
        spawned->pos.x += 14 * ONE_PIXEL;
        spawned->pos.z += 16 * ONE_PIXEL;
        spawned->noShadow = 0;
        spawned->ownDepth = 1;
        spawned->sprite->depth = mario->sprite->depth - 3;
        HERO_PLAY(spawned, FIRE_BALL_FLY, SPRITE_FIRE_BALL, ANIM_LOOP);
        HERO_PLAY(mario, MARIO_FIRE_THROW, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);

        self->sprite->flipX = 0;
        HERO_PLAY(luigi, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, ANIM_HOLD_LAST);

        /* the new ball flies up to Luigi's aim point */
        Actor *newest = mario->child;
        if (IN_PLAY(newest))
        {
            path_set_end(newest, luigi->aim_x() + 6, luigi->aim_y(), 12, -1);
            Actor *newest = mario->child;
            newest->set_peak(100);
            path_set_jump_speed(mario->child, Q8(4.0));
        }

        mario->child->timing &= 0xFFF;
        self->state = fire_adv_strike;
    }
}

/* Mario's big ball comes in: B in time, Luigi swings his hammer at it; a miss lets it burn. */
static void fire_adv_strike(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    /* B counts from 22 steps before the end of the way to 9 before it; the slow motion starts 24 before */
    path_step(mario->child);
    s32 perFrame = mario->child->motionStart;
    s32 slowStart = pressEnd + perFrame * -24;
    s32 goOnFrom = pressEnd - (perFrame * 12 - perFrame) * 2;
    s32 pressStart = goOnFrom;
    pressEnd += perFrame * -9;
    if (mario->child->progress < pressEnd)
        mario->child->arrived = 0;

    if (mario->child->timing >> 12 == TIMING_PENDING)
    {
        if (mario->child->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the B button shows for Luigi in the window */
        if (mario->child->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, -40, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->child->timing &= 0xFFF;
                mario->child->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->child->timing >> 12 == TIMING_PENDING)
        {
            /* the window is over: a miss */
            if (mario->child->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                mario->child->timing &= 0xFFF;
                mario->child->timing |= TIMING_MISSED << 12;
                body_speed_slow(mario, luigi, target, 100);
                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (mario->child->progress <= pressEnd && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->child->timing &= 0xFFF;
                    mario->child->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    s32 result = mario->child->timing >> 12;

    /* B in time: Luigi swings his hammer at the ball */
    if (result != TIMING_PENDING && mario->child->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
    {
        /* the first two hits say GOOD, the later ones GREAT */
        if (luigi->work[PRESS_STAGE] <= 1)
        {
            luigi->work[PRESS_STAGE]++;
            battle_word_show(WORD_GOOD, luigi, 0, -40);
        }
        else
        {
            battle_word_show(WORD_GREAT, luigi, 0, -40);
        }

        mario->state = NULL;
        if (IN_PLAY(mario->child))
            mario->child->state = fire_adv_ball_swing;

        return;
    }

    if (!mario->child->arrived)
        return;

    /* the ball burns out; Mario crouches, and Luigi runs off smoking */
    play_sound(SE_LUIGI_YELP, -1);
    sprite_set_action(mario->child, FIRE_BALL_BURN, SAME_SPRITE, 0);
    mario->child->noShadow = 1;
    mario->child->sprite->endMode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    HERO_PLAY(mario, MARIO_FIRE_CROUCH, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_FIRE_RUN_SMOKING, SPRITE_LUIGI_FIRE, ANIM_HOLD_LAST);

    self->state = fire_adv_missed_burn;
}

/* Luigi missed: the big ball falls down on Mario, who hits it on to the target. */
static void fire_adv_missed_burn(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_CLASH, -1);
        HERO_PLAY(luigi, HERO_STAND, SPRITE_LUIGI, ANIM_LOOP);
        actor_release(mario->child);

        if (IN_PLAY(mario->child))
        {
            path_set_end(mario->child, mario->aim_x(), mario->aim_y(), (mario->baseZ / ONE_PIXEL) + 8, -1);
            path_set_accel(mario->child, 0, Q8(0.4));
        }

        self->state = fire_adv_missed_fall;
    }
}

static void fire_adv_missed_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario->child);

    if (mario->child->arrived)
    {
        play_sound(SE_FIRE_BALL, -1);
        HERO_PLAY(mario, MARIO_FIRE_BURNT, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
        if (IN_PLAY(mario->child))
            mario->child->state = fire_adv_missed_ball_launch;

        self->state = fire_adv_missed_return;
    }
}

static void fire_adv_missed_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (!mario->sprite->animDone)
        return;
    if (mario->child != NULL)
        return;

    play_sound(SE_BRO_HURRY, -1);
    HERO_GO_HOME(luigi, Q8(4.0));
    HERO_WALK(luigi);
    luigi->walk_to_end();

    HERO_GO_HOME(mario, Q8(4.0));
    HERO_WALK(mario);
    mario->walk_to_end();
}

static void fire_adv_missed_ball_launch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if (IN_PLAY(mario->child))
    {
        path_set_end(mario->child, target->aim_x(), target->aim_y(), target->aim_z() - 8, -1);
        Actor *ball = mario->child;
        ball->set_peak(32);
        path_set_jump_speed(mario->child, Q8(8.0));
    }

    self->state = fire_adv_missed_ball_hit;
}

static void fire_adv_missed_ball_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_step(mario->child);

    if (mario->child->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_BUMP, -1);
        mario->child->statusArg = 70;
        mario->child->statusExtra = Q8(1.0);
        bro_attack_hit(mario->child, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(FIRE_HIT_ADV_MISSED) | HIT_FIRE |
                           HIT_PIERCES | HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
        mario->child->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_FIRE_HIT_BIG, target->aim_x(), target->aim_y(), 0, target);
        }

        self->state = fire_adv_missed_ball_end;
    }
}

static void fire_adv_missed_ball_end(Actor *self)
{
    actor_release(gWorld->slots[SLOT_MARIO]->body.child);
}

static void fire_adv_ball_swing(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_SWING, -1);
    HERO_PLAY(luigi, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, ANIM_HOLD_LAST);
    luigi->path_start(8);
    self->state = fire_adv_ball_launch;
}

/* ==========================================================================
 * Advanced form: the big ball flies, Mario jumps up
 * ========================================================================== */

/* Luigi's hammer sends the big ball up and over the target. */
static void fire_adv_ball_launch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(self);

    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);

        /* the ball's path goes over the target, as a jump */
        if (IN_PLAY(self))
        {
            path_set_end(self, target->aim_x(), target->aim_y(), target->aim_z() - 10, -1);
            self->jump_over(target, 32);
            path_set_jump_speed(self, Q8(8.0));
        }

        self->sprite->flipX = 1;
        mario->timing &= 0xFFF;
        self->work[PRESS_WAITING] = 1;
        self->timing &= 0xFFF;
        self->state = fire_adv_ball_fly;
    }
}

/* The big ball flies to the target. A in time, the ball goes up to Mario; otherwise it hits the target. */
static void fire_adv_ball_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    /* Mario takes the ball's timing, so his window follows the ball */
    path_step(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;

    /* A counts from the 4th to the 9th step of the way; the slow motion starts at step 2 */
    s32 perFrame = mario->motionStart;
    s32 slowStart = perFrame * 2;
    s32 pressStart = perFrame * 4;
    s32 goOnFrom = pressStart;
    s32 pressEnd = perFrame * 9;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the A button shows for Mario in the window */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, -24, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, 32, -32);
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
                    battle_word_show(WORD_MISS, mario, 32, -32);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    /* A in time: the ball goes up to Mario, and the advanced form starts */
    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result == TIMING_HIT)
    {
        if (IN_PLAY(self))
            self->state = fire_adv_ball_reach_mario;
        if (IN_PLAY(mario))
            mario->state = fire_adv_start;

        return;
    }

    /* the next ball can be thrown now */
    if (self->step_reached(pressEnd) && self->work[PRESS_WAITING] != 0)
    {
        self->work[PRESS_WAITING] = 0;
        if (IN_PLAY(mario))
            mario->state = fire_adv_throw;
    }

    if (!self->arrived)
        return;

    /* the ball lands on the target with a fire hit */
    play_sound(SE_HIT, -1);
    self->statusArg = 40;
    self->statusExtra = Q8(1.0);
    bro_attack_hit(self, target, 0, 0,
                   HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(FIRE_HIT_BALL) | HIT_FIRE |
                       HIT_PIERCES | HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->pos.count++;

    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_FIRE_HIT, target->aim_x(), target->aim_y(), 0, target);
    }

    self->state = fire_bros_ball_end;
}

static void fire_bros_ball_end(Actor *self)
{
    actor_release(self);
}

/* All balls are up: Mario jumps off Luigi's head up to the big ball. */
static void fire_adv_jump_on_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_BRO_JUMP, -1);
    HERO_ACT(mario, HERO_JUMP);
    mario->sprite->flipX = 1;

    if (IN_PLAY(mario))
    {
        path_set_end(mario, luigi->aim_x(), luigi->aim_y(), luigi->aim_z() - 20, -1);
        mario->jump_over(luigi, 2);
        path_set_jump_speed(mario, Q8(5.0));
    }

    self->state = fire_adv_jump_to_ball;
}

static void fire_adv_jump_to_ball(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    s32 squashHeight = luigi->ofsZ - 4;
    s32 zA = mario->pos.z;
    if (zA < mario->baseZ && zA < luigi->pos.z + squashHeight * ONE_PIXEL)
        luigi->sprite->scaleY = DIV(zA, squashHeight);

    if (mario->arrived)
    {
        play_sound(SE_BRO_JUMP, -1);
        mario->sprite->flipX = 0;
        HERO_JUMP_TO(mario, mario->child->aim_x() - 20, mario->child->aim_y(),
                     mario->child->baseZ / ONE_PIXEL, mario->child->baseZ / ONE_PIXEL + 2, Q8(5.0));

        HERO_PLAY(mario, MARIO_FIRE_LEAN_BACK, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
        mario->timing &= 0xFFF;
        self->state = fire_adv_final_swing;
    }
}

/* ==========================================================================
 * Advanced form: Mario jumps up; the final swing
 * ========================================================================== */

/* Mario's final swing: A in time (GREAT) sends the ball on; otherwise Mario slaps it down. */
static void fire_adv_final_swing(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(mario);

    /* Luigi gets up again, a step at a time */
    if (luigi->sprite->scaleY < Q8(1.0))
    {
        luigi->sprite->scaleY += 16;
        if (luigi->sprite->scaleY > Q8(1.0))
            luigi->sprite->scaleY = Q8(1.0);
    }

    /* A counts from the end of the way to 8 steps after it; the slow motion starts 4 steps before the end */
    s32 perFrame = mario->motionStart;
    s32 slowStart = -(perFrame << 2) + PATH_END;
    s32 pressStart = PATH_END;
    s32 pressEnd = pressStart + perFrame * 8;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the A button shows for Mario in the window */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 32, 0, BUTTON_TAP);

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
        /* the window is over: a miss */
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

    /* a hit in time: Mario's swing goes on */
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = fire_adv_good_strike;
        self->state(self);
        return;
    }

    /* from the start of the window Mario winds up */
    if (mario->step_reached(pressStart) && IN_PLAY(mario))
    {
        sprite_set_action(mario, MARIO_FIRE_WIND_UP, SPRITE_MARIO_FIRE, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!mario->arrived)
        return;

    /* no GREAT in time: the ball drops down, and Mario slaps it */
    play_sound(SE_WIND_UP, -1);
    Actor *child = mario->child;
    if (IN_PLAY(child))
        child->state = fire_adv_weak_ball_drop;

    HERO_PLAY(mario, MARIO_FIRE_SLAP, SPRITE_MARIO_FIRE, ANIM_LOOP);
    self->state = fire_adv_weak_hang;
}

static void fire_adv_weak_hang(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (IN_PLAY(mario))
        {
            path_set_end(mario, mario->aim_x(), mario->aim_y(), 0, -1);
            path_set_accel(mario, 0, Q8(0.4));
        }

        HERO_PLAY(mario, MARIO_FIRE_MISS, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
        self->state = fire_adv_weak_fall;
    }
}

static void fire_adv_weak_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_FIRE_MISS_FALL, SPRITE_MARIO_FIRE, ANIM_LOOP);
        self->state = fire_adv_weak_return;
    }
}

static void fire_adv_weak_return(Actor *self)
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

/* The ball bounces on the ground halfway to the target. */
static void fire_adv_weak_ball_drop(Actor *self)
{
    Actor *target = self->target;

    if (IN_PLAY(self))
    {
        s32 midX = ((target->baseX + self->baseX) / ONE_PIXEL + target->ofsX) / 2;

        path_set_end(self, midX, ((target->baseY + self->baseY) / ONE_PIXEL + target->ofsY) / 2, 0, -1);
        self->set_peak(self->baseZ / ONE_PIXEL + 2);
        path_set_jump_speed(self, Q8(3.0));
    }

    self->state = fire_adv_weak_ball_bounce;
}

static void fire_adv_weak_ball_bounce(Actor *self)
{
    Actor *target = self->target;

    path_step(self);

    if (self->arrived)
    {
        play_sound(SE_FIRE_BALL, -1);

        if (IN_PLAY(self))
        {
            path_set_end(self, ((target->baseX + self->baseX) / ONE_PIXEL + target->ofsX) / 2,
                         ((target->baseY + self->baseY) / ONE_PIXEL + target->ofsY) / 2, 0, -1);
            s32 clearance = (80 - (target->pos.z / ONE_PIXEL + target->ofsZ)) / 2;
            self->jump_over(target, clearance);
            path_set_jump_speed(self, Q8(5.0));
        }

        self->state = fire_adv_weak_ball_hit;
    }
}

/* ==========================================================================
 * Advanced form: the weak and the good hits
 * ========================================================================== */

/* The ball that Mario slapped down hits the target with a weak blow. */
static void fire_adv_weak_ball_hit(Actor *self)
{
    Actor *target = self->target;

    path_step(self);

    if (self->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_BUMP, -1);
        self->statusArg = 25;
        self->statusExtra = Q8(1.0);
        bro_attack_hit(self, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(FIRE_HIT_ADV_WEAK) | HIT_FIRE |
                           HIT_PIERCES | HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->pos.count++;

        /* the fire effect depends on the ball's picture */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            switch (self->sprite->anim)
            {
            case FIRE_BALL_FLY_2:
            case FIRE_BALL_FLY_3:
            case FIRE_BALL_FLY_4:
            case FIRE_BALL_FLY_5:
            case FIRE_BALL_BIGGEST:
                effect_spawn_at(EFFECT_FIRE_HIT_BIG, target->aim_x(), target->aim_y(), 0, target);
                break;

            default:
                effect_spawn_at(0, target->aim_x(), target->aim_y(), 0, target);
                break;
            }
        }

        /* after the hit the ball is used up */
        if (IN_PLAY(self))
            self->state = fire_bros_ball_end;
    }
}

static void fire_adv_good_strike(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    play_sound(SE_ENEMY_SHOOT, -1);
    Actor *childBody = mario->child;
    if (IN_PLAY(childBody))
        childBody->state = fire_adv_good_ball_launch;

    HERO_PLAY(mario, MARIO_FIRE_SLAP, SPRITE_MARIO_FIRE, ANIM_LOOP);
    self->state = fire_adv_good_hang;
}

static void fire_adv_good_hang(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (IN_PLAY(mario))
        {
            path_set_end(mario, mario->aim_x(), mario->aim_y(), 0, -1);
            path_set_accel(mario, 0, Q8(0.4));
        }

        HERO_PLAY(mario, MARIO_FIRE_HANG, SPRITE_MARIO_FIRE, ANIM_HOLD_LAST);
        self->state = fire_adv_good_fall;
    }
}

static void fire_adv_good_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_LANDING, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_ACT(mario, HERO_LAND);
        self->state = fire_adv_good_return;
    }
}

static void fire_adv_good_return(Actor *self)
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

/* After a good hit, the big ball is launched at the target; a fire ring shows at some of its pictures. */
static void fire_adv_good_ball_launch(Actor *self)
{
    Actor *target = self->target;

    /* a fire ring shows at the five bigger sizes; the others have none */
    switch (self->sprite->anim)
    {
    case FIRE_BALL_FLY_2:
        effect_spawn_at(EFFECT_FIRE_RING, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        break;

    case FIRE_BALL_FLY_3:
        effect_spawn_at(EFFECT_FIRE_RING, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        break;

    case FIRE_BALL_FLY_4:
        effect_spawn_at(EFFECT_FIRE_RING, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        break;

    case FIRE_BALL_FLY_5:
        effect_spawn_at(EFFECT_FIRE_RING, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        break;

    case FIRE_BALL_BIGGEST:
        effect_spawn_at(EFFECT_FIRE_RING, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        break;

    default:
        effect_spawn_at(EFFECT_NONE, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        break;
    }

    /* the ball flies to the target and speeds up */
    if (IN_PLAY(self))
    {
        path_set_end(self, target->aim_x() - 8, target->aim_y(), target->aim_z() - 8, -1);
        path_set_accel(self, Q8(5.0), Q8(0.2));
    }

    self->state = fire_adv_good_ball_hit;
}

/* After a good hit, the big ball hits the target hard, with a burning effect that depends on the ball's
 * picture. */
static void fire_adv_good_ball_hit(Actor *self)
{
    Actor *target = self->target;

    path_accel_step(self);

    if (self->arrived)
    {
        target->part->staysUp = 0;
        play_sound(SE_FLARE, -1);
        self->statusArg = 95;
        self->statusExtra = Q8(1.0);
        bro_attack_hit(self, target, 0, 0,
                       HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_GRADE(FIRE_HIT_ADV_GOOD) | HIT_FIRE |
                           HIT_PIERCES | HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->pos.count++;

        /* the burning effect shows if the target is still there */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            switch (self->sprite->anim)
            {
            case FIRE_BALL_FLY_2:
                effect_spawn_at(EFFECT_BURNING_BRO_HIT, target->aim_x(), target->aim_y(), 0, target);
                break;
            case FIRE_BALL_FLY_3:
                effect_spawn_at(EFFECT_BURNING_BRO_HIT_2, target->aim_x(), target->aim_y(), 0, target);
                break;
            case FIRE_BALL_FLY_4:
                effect_spawn_at(EFFECT_BURNING_BRO_HIT_3, target->aim_x(), target->aim_y(), 0, target);
                break;
            case FIRE_BALL_FLY_5:
                effect_spawn_at(EFFECT_BURNING_BRO_HIT_4, target->aim_x(), target->aim_y(), 0, target);
                break;
            case FIRE_BALL_BIGGEST:
                effect_spawn_at(EFFECT_BURNING_BRO_HIT_5, target->aim_x(), target->aim_y(), 0, target);
                break;
            default:
                effect_spawn_at(0, target->aim_x(), target->aim_y(), 0, target);
                break;
            }
        }

        if (IN_PLAY(self))
            self->state = fire_bros_ball_end;
    }
}
