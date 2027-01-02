/* The solo hammer attack of Luigi (gLuigiSoloAttacks[1]): he walks up to the target, holds the hammer up and
 * swings it on the button. He stops farther from the target than Mario and is a little slower before and
 * after; mario_hammer.cpp has the list. */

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

static void luigi_hammer_walk(Actor *self);
static void luigi_hammer_arrive(Actor *self);
static void luigi_hammer_raise(Actor *self);
static void luigi_hammer_raised(Actor *self);
static void luigi_hammer_hold(Actor *self);
static void luigi_hammer_wait_press(Actor *self);
static void luigi_hammer_weak_hit(Actor *self);
static void luigi_hammer_weak_rest(Actor *self);

static void luigi_hammer_weak_end(Actor *self);
static void luigi_hammer_weak_return(Actor *self);
static void luigi_hammer_good_swing(Actor *self);
static void luigi_hammer_good_hit(Actor *self);
static void luigi_hammer_good_rest(Actor *self);
static void luigi_hammer_good_put_away(Actor *self);
static void luigi_hammer_good_end(Actor *self);
static void luigi_hammer_good_return(Actor *self);

bool luigi_hammer_start(Actor *self)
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
    self->state = luigi_hammer_walk;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void luigi_hammer_walk(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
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
    HERO_GO_TO(luigi, target->aim_x() - 40, target->aim_y(), 0, Q8(3.0));
    HERO_WALK(luigi);
    self->state = luigi_hammer_arrive;
}

static void luigi_hammer_arrive(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        luigi->path_start(11);
        self->state = luigi_hammer_raise;
    }
}

static void luigi_hammer_raise(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_PLAY(luigi, HAMMER_RAISE, SPRITE_LUIGI_HAMMER, ANIM_HOLD_LAST);
        self->state = luigi_hammer_raised;
    }
}

static void luigi_hammer_raised(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(4);
        self->state = luigi_hammer_hold;
    }
}

static void luigi_hammer_hold(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        play_sound(SE_SOFT_LANDING, -1);
        HERO_PLAY(luigi, HAMMER_HOLD, SPRITE_LUIGI_HAMMER, ANIM_LOOP);
        luigi->path_start(20);
        luigi->timing &= 0xFFF;
        self->state = luigi_hammer_wait_press;
    }
}

/* Luigi holds the hammer and waits for B: a press in time makes a good swing, a miss a weak hit. */
static void luigi_hammer_wait_press(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;

    path_advance_flagged(luigi);
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* a press in the window is a hit */
        if (luigi->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON))
        {
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_HIT << 12;
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            /* no press by the end: a miss */
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_MISSED << 12;
            }
            else if (luigi->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = luigi_hammer_good_swing;
        self->state(self);
        return;
    }

    if (!luigi->arrived)
        return;

    /* the hammer breaks: a weak hit follows */
    HERO_PLAY(luigi, HAMMER_BREAK, SPRITE_LUIGI_HAMMER, ANIM_HOLD_LAST);
    luigi->path_start(8);
    self->state = luigi_hammer_weak_hit;
}

static void luigi_hammer_weak_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        luigi->statusArg = chance;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_SOLO | HIT_GRADE(SOLO_WEAK) | HIT_AS_HAMMER |
                           HIT_PIERCES | HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        luigi->pos.count++;
        self->state = luigi_hammer_weak_rest;
    }
}

static void luigi_hammer_weak_rest(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(15);
        self->state = luigi_hammer_weak_end;
    }
}

static void luigi_hammer_weak_end(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_STAND_STILL(luigi);
        luigi->path_start(2);
        self->state = luigi_hammer_weak_return;
    }
}

static void luigi_hammer_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void luigi_hammer_good_swing(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY(luigi, HAMMER_STRIKE, SPRITE_LUIGI_HAMMER, ANIM_HOLD_LAST);
    luigi->path_start(1);
    self->state = luigi_hammer_good_hit;
}

static void luigi_hammer_good_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;
    s32 chance = 0;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);
        luigi->statusArg = chance;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_SOLO | HIT_GRADE(SOLO_GOOD) | HIT_AS_HAMMER |
                           HIT_PIERCES | HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        luigi->pos.count++;
        self->state = luigi_hammer_good_rest;
    }
}

static void luigi_hammer_good_rest(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_PLAY(luigi, HAMMER_LEAN, SPRITE_LUIGI_HAMMER, ANIM_LOOP);
        luigi->path_start(20);
        self->state = luigi_hammer_good_put_away;
    }
}

static void luigi_hammer_good_put_away(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_PLAY(luigi, HAMMER_PUT_AWAY, SPRITE_LUIGI_HAMMER, ANIM_HOLD_LAST);
        self->state = luigi_hammer_good_end;
    }
}

static void luigi_hammer_good_end(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_STAND_STILL(luigi);
        luigi->path_start(2);
        self->state = luigi_hammer_good_return;
    }
}

static void luigi_hammer_good_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}
