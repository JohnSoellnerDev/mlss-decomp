/* The solo hammer attack of Mario (gMarioSoloAttacks[1]): he walks up to the target, holds the hammer up and
 * swings it on the button.
 *
 * Luigi's (luigi_hammer.cpp) has the same steps and the same 20 frames for the press. A heavy bro does it at
 * 0.8 times the speed and a light one at 1.6 times. What differs:
 *                                       Mario    Luigi
 *   button                              A        B
 *   stops before the target             32 px    40 px
 *   waits before he lifts the hammer    8        11 frames
 *   leans on it after a good hit        18       20 frames */

#include "global.h"
#include "battle/actor.h"
#include "battle/bros/hero_moves.h"
#include "struct/party.h"
#include "battle/bros/solo_hammer.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/script.h"
#include "struct/sound_ids.h"
#include "struct/world.h"
#include "system/sound.h"
#include "battle/battle_draw.h"

static void mario_hammer_walk(Actor *self);
static void mario_hammer_arrive(Actor *self);
static void mario_hammer_raise(Actor *self);
static void mario_hammer_raised(Actor *self);
static void mario_hammer_hold(Actor *self);
static void mario_hammer_wait_press(Actor *self);
static void mario_hammer_weak_hit(Actor *self);
static void mario_hammer_weak_rest(Actor *self);

static void mario_hammer_weak_end(Actor *self);
static void mario_hammer_weak_return(Actor *self);
static void mario_hammer_good_swing(Actor *self);
static void mario_hammer_good_hit(Actor *self);
static void mario_hammer_good_rest(Actor *self);
static void mario_hammer_good_put_away(Actor *self);
static void mario_hammer_good_end(Actor *self);
static void mario_hammer_good_return(Actor *self);

bool mario_hammer_start(Actor *self)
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
    self->state = mario_hammer_walk;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void mario_hammer_walk(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = Q8(0.8);
        self->sprite->animSpeed = 80 * 16 / 100;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = Q8(1.6);
        self->sprite->animSpeed = 160 * 16 / 100;
    }

    play_sound(SE_BRO_RUN, -1);
    HERO_GO_TO(mario, target->aim_x() - 32, target->aim_y(), 0, Q8(3.0));
    HERO_WALK(mario);
    self->state = mario_hammer_arrive;
}

static void mario_hammer_arrive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        mario->path_start(8);
        self->state = mario_hammer_raise;
    }
}

static void mario_hammer_raise(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_PLAY(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
        self->state = mario_hammer_raised;
    }
}

static void mario_hammer_raised(Actor *self)
{
    ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    if (marioPart->body.sprite->animDone)
    {
        if (IN_PLAY(&marioPart->body))
        {
            marioPart->body.motionStart = DIV(PATH_END, 4);
            marioPart->body.progress = 0;
            marioPart->body.arrived = 0;
        }

        self->state = mario_hammer_hold;
    }
}

static void mario_hammer_hold(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        play_sound(SE_SOFT_LANDING, -1);
        HERO_PLAY(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, ANIM_LOOP);
        mario->path_start(20);
        mario->timing &= 0xFFF;
        self->state = mario_hammer_wait_press;
    }
}

/* 20 frames to press A in; without a press the hammer drops by itself. */
static void mario_hammer_wait_press(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;

    path_advance_flagged(mario);
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* a press in the window is a hit */
        if (mario->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
        {
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_HIT << 12;
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
            }
            else if (mario->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    /* a good press: the good swing starts */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = mario_hammer_good_swing;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    /* the hammer breaks: a weak hit follows */
    HERO_PLAY(mario, HAMMER_BREAK, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    mario->path_start(8);
    self->state = mario_hammer_weak_hit;
}

static void mario_hammer_weak_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        mario->statusArg = chance;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_SOLO | HIT_GRADE(SOLO_WEAK) | HIT_AS_HAMMER |
                           HIT_PIERCES | HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        mario->pos.count++;
        self->state = mario_hammer_weak_rest;
    }
}

static void mario_hammer_weak_rest(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(15);
        self->state = mario_hammer_weak_end;
    }
}

static void mario_hammer_weak_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_STAND_STILL(mario);
        mario->path_start(2);
        self->state = mario_hammer_weak_return;
    }
}

static void mario_hammer_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void mario_hammer_good_swing(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    HERO_PLAY(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    mario->path_start(1);
    self->state = mario_hammer_good_hit;
}

static void mario_hammer_good_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);
        mario->statusArg = chance;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_SOLO | HIT_GRADE(SOLO_GOOD) | HIT_AS_HAMMER |
                           HIT_PIERCES | HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        mario->pos.count++;
        self->state = mario_hammer_good_rest;
    }
}

static void mario_hammer_good_rest(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, HAMMER_LEAN, SPRITE_MARIO_HAMMER, ANIM_LOOP);
        mario->path_start(18);
        self->state = mario_hammer_good_put_away;
    }
}

static void mario_hammer_good_put_away(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_PLAY(mario, HAMMER_PUT_AWAY, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
        self->state = mario_hammer_good_end;
    }
}

static void mario_hammer_good_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_STAND_STILL(mario);
        mario->path_start(2);
        self->state = mario_hammer_good_return;
    }
}

static void mario_hammer_good_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}
