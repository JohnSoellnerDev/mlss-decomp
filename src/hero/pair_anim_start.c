/* Chopper Bros. (gMarioBrosAttacks[3]), first part: Mario hammers Luigi into the ground (A), who then burrows
 * along under him; sprite_fx.c goes on with Mario's jump. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "hero/pair_anim_start.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/sprite_fx.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* The first state of the attack */
s32 chopper_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, chopper_bros_line_up);
    return 1;
}

void chopper_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *data;

    gWorld->brosMove = BROS_CHOPPER;
    gWorld->mode.bits.advance = (gParty->bros[0].hintHammer & 1) + (gParty->bros[0].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        path_set_end(luigi, data->homeX / 0x100 + 0x14, data->homeY / 0x100 - 0x10, data->homeZ / 0x100, -1);
        path_set_speed(luigi, 0x200);
    }
    HERO_REST_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        path_set_end(mario, data->homeX / 0x100 - 0x14, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
        path_set_speed(mario, 0x200);
    }
    HERO_REST(mario);
    self->state = chopper_bros_mario_arrive;
}

void chopper_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == 0)
    {
        HERO_START_PATH(mario, 0x10);
        self->state = chopper_bros_get_ready;
    }
}

void chopper_bros_raise_hammer(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_LOOP(mario, 1, 0x2024);
        HERO_START_PATH(mario, 20);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = chopper_bros_hammer_luigi;
    }
}

void chopper_bros_hammer_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepStart;
    s32 stepEnd;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepStart = 0;
    stepEnd = PATH_END;
    path_advance_flagged(mario);

    if (mario->progress < stepEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, stepStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, stepStart, stepEnd, mario, A_BUTTON, 0, 0, 3, 0x16, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, 0x16, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, chopper_bros_bury_luigi);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7E, -1);
    HERO_PLAY_ONCE(mario, 9, 0x2024);
    HERO_PLAY_ONCE(luigi, 6, 0x2062);
    effect_spawn_at(0, POS_PX(mario), luigi);
    self->state = chopper_bros_missed_start;
}

/* Mario only knocks Luigi over, who tumbles into the target. */
void chopper_bros_missed_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(mario, 2, 0x2033);
        HERO_PLAY_ONCE(luigi, 7, 0x2062);
        self->state = chopper_bros_missed_dash;
    }
}

void chopper_bros_missed_dash(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x7E, -1);
        effect_spawn_at(0, POS_PX(luigi), luigi);
        HERO_PLAY_LOOP(luigi, 8, 0x2062);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 8, AIM_Y(target), 8, -1);
            path_set_speed(luigi, 0x200);
        }
        self->state = chopper_bros_missed_hit;
    }
}

void chopper_bros_missed_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x63, -1);
        HIT_TARGET(luigi, target,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_AS_HAMMER | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x6E3, target, 0, 20);
        HERO_PLAY_LOOP(luigi, 9, 0x2062);
        self->state = chopper_bros_missed_recoil;
    }
}

void chopper_bros_missed_recoil(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0xC, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 4, 0x500);
        }
        HERO_PLAY_ONCE(luigi, 0, 0x2005);
        self->state = chopper_bros_missed_land;
    }
}

void chopper_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void chopper_bros_bury_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(mario, 2, 0x2024);
    HERO_PLAY_ONCE(luigi, 1, 0x2062);
    effect_spawn_at(0x2FE6, mario->posX / 0x100 + 0x18, mario->posY / 0x100, mario->posZ / 0x100 + 0x18,
                    luigi);
    self->state = chopper_bros_wait_buried;
}
