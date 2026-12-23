/* The solo hammer attacks of Mario and Luigi (gMarioSoloAttacks[1], gLuigiSoloAttacks[1]): the hero walks up to
 * the target, holds the hammer up and swings it on the button. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/script.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/battle_sound.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_pair_meet.h"
#include "system/agb_main.h"
#include "hero/timed_press.h"
#include "hero/world_mode.h"
#include "system/ram_routines.h"
#include "script/slot_values.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

u32 mario_hammer_start(struct Actor *self)
{
    START_HERO_ATTACK(self, mario_hammer_walk);
    return 1;
}

void mario_hammer_walk(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    SET_SPEED_BY_WEIGHT(self, 80, 160);
    play_sound(SE_BRO_RUN, -1);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_X(target) - 0x20, AIM_Y(target), 0, -1);
        path_set_speed(mario, 0x300);
    }
    HERO_REST(mario);
    self->state = mario_hammer_arrive;
}

void mario_hammer_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        HERO_START_PATH(mario, 8);
        self->state = mario_hammer_raise;
    }
}

void mario_hammer_raised(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    if (marioPart->body.sprite->flags.bits.animDone)
    {
        HERO_START_PATH(&marioPart->body, 4);
        self->state = mario_hammer_hold;
    }
}

void mario_hammer_hold(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        play_sound(0x7C, -1);
        HERO_PLAY_LOOP(mario, 1, SPRITE_MARIO_HAMMER);
        HERO_START_PATH(mario, 20);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = mario_hammer_wait_press;
    }
}

/* 20 frames to press A in; without a press the hammer drops by itself. */
void mario_hammer_wait_press(struct Actor *self)
{
    struct Actor *mario;
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(mario);
    if (mario->progress < pressEnd)
        mario->flags.bits.absTarget = 0;
    PRESS_ALONE(mario, A_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(mario, pressStart, pressEnd, mario_hammer_good_swing)
    if (!mario->flags.motion.done)
        return;
    HERO_PLAY_ONCE(mario, 3, SPRITE_MARIO_HAMMER);
    HERO_START_PATH(mario, 8);
    self->state = mario_hammer_weak_hit;
}

void mario_hammer_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_SOLO | HIT_STEP(0) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        self->state = mario_hammer_weak_rest;
    }
}

void mario_hammer_weak_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(mario, 0xF);
        self->state = mario_hammer_weak_end;
    }
}

void mario_hammer_weak_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        HERO_START_PATH(mario, 2);
        self->state = mario_hammer_weak_return;
    }
}

void mario_hammer_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void mario_hammer_good_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    HERO_PLAY_ONCE(mario, 2, SPRITE_MARIO_HAMMER);
    HERO_START_PATH(mario, 1);
    self->state = mario_hammer_good_hit;
}

void mario_hammer_good_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(SE_HAMMER_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_MARIO | HIT_HAMMER | HIT_SOLO | HIT_STEP(1) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        self->state = mario_hammer_good_rest;
    }
}

void mario_hammer_good_rest(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 4, SPRITE_MARIO_HAMMER);
        HERO_START_PATH(mario, 0x12);
        self->state = mario_hammer_good_put_away;
    }
}

void mario_hammer_good_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_STAND(mario);
        HERO_START_PATH(mario, 2);
        self->state = mario_hammer_good_return;
    }
}

void mario_hammer_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void mario_hammer_good_put_away(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        HERO_PLAY_ONCE(mario, 5, SPRITE_MARIO_HAMMER);
        self->state = mario_hammer_good_end;
    }
}

void mario_hammer_raise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        HERO_PLAY_ONCE(mario, 0, SPRITE_MARIO_HAMMER);
        self->state = mario_hammer_raised;
    }
}

u32 luigi_hammer_start(struct Actor *self)
{
    START_HERO_ATTACK(self, luigi_hammer_walk);
    return 1;
}

void luigi_hammer_walk(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    SET_SPEED_BY_WEIGHT(self, 80, 160);
    play_sound(SE_BRO_RUN, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(target) - 0x28, AIM_Y(target), 0, -1);
        path_set_speed(luigi, 0x300);
    }
    HERO_REST(luigi);
    self->state = luigi_hammer_arrive;
}

void luigi_hammer_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_START_PATH(luigi, 0xB);
        self->state = luigi_hammer_raise;
    }
}

void luigi_hammer_raised(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 4);
        self->state = luigi_hammer_hold;
    }
}

void luigi_hammer_hold(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        play_sound(0x7C, -1);
        HERO_PLAY_LOOP(luigi, 1, SPRITE_LUIGI_HAMMER);
        HERO_START_PATH(luigi, 20);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = luigi_hammer_wait_press;
    }
}

void luigi_hammer_wait_press(struct Actor *self)
{
    struct Actor *luigi;
    s32 pressEnd;
    s32 pressStart;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);
    if (luigi->progress < pressEnd)
        luigi->flags.bits.absTarget = 0;
    PRESS_ALONE(luigi, B_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, luigi_hammer_good_swing)
    if (!luigi->flags.motion.done)
        return;
    HERO_PLAY_ONCE(luigi, 3, SPRITE_LUIGI_HAMMER);
    HERO_START_PATH(luigi, 8);
    self->state = luigi_hammer_weak_hit;
}

void luigi_hammer_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_SOLO | HIT_STEP(0) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        self->state = luigi_hammer_weak_rest;
    }
}

void luigi_hammer_weak_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 0xF);
        self->state = luigi_hammer_weak_end;
    }
}

void luigi_hammer_weak_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_STAND(luigi);
        HERO_START_PATH(luigi, 2);
        self->state = luigi_hammer_weak_return;
    }
}

void luigi_hammer_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        BROS_RETURN_HOME(mario, luigi, 0x400);
    }
}

void luigi_hammer_good_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(luigi, 2, SPRITE_LUIGI_HAMMER);
    HERO_START_PATH(luigi, 1);
    self->state = luigi_hammer_good_hit;
}

void luigi_hammer_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(SE_HAMMER_HIT, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_SOLO | HIT_STEP(1) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        self->state = luigi_hammer_good_rest;
    }
}

void luigi_hammer_good_rest(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(luigi, 4, SPRITE_LUIGI_HAMMER);
        HERO_START_PATH(luigi, 20);
        self->state = luigi_hammer_good_put_away;
    }
}

void luigi_hammer_good_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_STAND(luigi);
        HERO_START_PATH(luigi, 2);
        self->state = luigi_hammer_good_return;
    }
}

void luigi_hammer_good_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void luigi_hammer_good_put_away(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_ONCE(luigi, 5, SPRITE_LUIGI_HAMMER);
        self->state = luigi_hammer_good_end;
    }
}

void luigi_hammer_raise(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_ONCE(luigi, 0, SPRITE_LUIGI_HAMMER);
        self->state = luigi_hammer_raised;
    }
}
