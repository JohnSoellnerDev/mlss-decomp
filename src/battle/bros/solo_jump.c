/* The solo jumps of Mario and Luigi (gMarioSoloAttacks[0], gLuigiSoloAttacks[0]). The states run on the hero
 * whose turn it is; a press just before the landing makes the hit a good one. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/solo_jump.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* ==========================================================================
 * Mario
 * ========================================================================== */

u32 mario_jump_start(struct Actor *self)
{
    START_HERO_ATTACK(self, mario_jump_step_forward);
    return 1;
}

void mario_jump_step_forward(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    SET_SPEED_BY_WEIGHT(self, 160, 40);

    effect_spawn_at(EFFECT_JUMP_PUFF, POS_PX(mario), mario);
    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, 24, 0);
        path_set_speed(mario, FIXED(3));
    }

    HERO_WALK(mario);
    self->state = mario_jump_arrive;
}

void mario_jump_arrive(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->flags.arrived)
    {
        HERO_START_PATH(mario, 2);
        self->state = mario_jump_wind_up;
    }
}

void mario_jump_wind_up(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        HERO_ACT_ONCE(mario, HERO_WIND_UP);
        self->state = mario_jump_leap;
    }
}

void mario_jump_leap(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_PX(target), -1);
            JUMP_ON_TOP(mario, target, 38, FIXED(6.5));
        }

        HERO_ACT_ONCE(mario, HERO_JUMP);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = mario_jump_fly;
    }
}

/* On the way to the target, waiting for the A button. A target in the air (more than 8 px up) sinks under
 * Mario's weight. */
void mario_jump_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 pressStart;
    s32 pathEnd;
    s32 pressEnd;
    s32 perFrame;
    s32 result;
    s32 x;
    s32 dx;
    s32 dy;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    pressStart -= perFrame * 8;
    pressEnd = perFrame * 4 + pathEnd;
    if (mario->progress < pressEnd)
        mario->flags.arrived = 0;

    PRESS_ALONE(mario, A_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(mario, pathEnd, pressEnd, mario_jump_good_hit)
    x = pressStart;

    if (x < 0)
        x = 0;
    if (x > S16_MAX)
        x = S16_MAX;
    if (step_reached_at(mario, x))
        battle_raise_events(BATTLE_EVENT_CUE);

    dx = mario->dhStep;
    dy = mario->arcBend;

    x = DIV(dy << 14, dx);
    if (step_reached_at(mario, x) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (step_reached(mario, PATH_END))
    {
        HERO_PLAY_ONCE(mario, HERO_STOMP, SPRITE_MARIO);

        if (target->baseZ > PIXELS(8))
        {
            target->target = mario;
            if (ACTOR_ACTIVE(target))
                target->state = mario_jump_target_hit;
        }
    }

    if (!mario->flags.arrived)
        return;

    play_sound(SE_STOMP, -1);
    SET_HIT_STATUS(mario, 0, FIXED(1));
    result = bro_attack_hit(mario, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_STEP(0) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(mario);
    else
        self->state = mario_jump_weak_pause;
}

void mario_jump_weak_pause(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = PATH_END;
            mario->progress = 0;
            mario->flags.arrived = 0;
        }

        self->state = mario_jump_weak_bounce;
    }
}

void mario_jump_weak_bounce(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 46, AIM_Y(mario), 0, -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 16, FIXED(6.2));
        }

        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = mario_jump_weak_land;
    }
}

void mario_jump_weak_land(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (arc_top_reached(mario))
    {
        HERO_ACT_ONCE(mario, HERO_FALL);
    }

    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY_ONCE(mario, ONLY_ACTION, SPRITE_MARIO_STUMBLE);
        effect_spawn_at(EFFECT_FALL_FLAT, POS_PX(mario), mario);
        self->state = mario_jump_weak_return;
    }
}

void mario_jump_weak_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(3.8));
    }
}

/* Actor.dh when a body starts its fall: -0x1B3 in 8.8 fixed point, eased back toward 0 each frame */
#define BODY_SPEED_Z_START -FIXED(1.7)

void mario_jump_good_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > PIXELS(8))
    {
        target->target = self;
        if (ACTOR_ACTIVE(target))
            target->state = mario_jump_target_hit;
    }

    play_sound(SE_HIT, -1);
    SET_HIT_STATUS(mario, 0, FIXED(1));
    result = bro_attack_hit(mario, target, 0, 0,
                            HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_STEP(1) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(mario);
    else
        self->state = mario_jump_good_pause;
}

void mario_jump_good_pause(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone)
    {
        HERO_START_PATH(mario, 6);
        self->state = mario_jump_good_bounce;
    }
}

/* Mario jumps all the way back to his place. */
void mario_jump_good_bounce(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, HOME_PX(mario->part), -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 22, FIXED(8.2));
        }

        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = mario_jump_good_land;
    }
}

/* Luigi goes home as soon as Mario starts to fall. */
void mario_jump_good_land(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    if (arc_top_reached(mario))
    {
        HERO_ACT_ONCE(mario, HERO_FALL);
        HERO_RETURN_HOME(luigi, FIXED(4));
    }

    if (mario->flags.arrived)
    {
        HERO_ACT_ONCE(mario, HERO_LAND);
        effect_spawn_at(EFFECT_LANDING, POS_PX(mario), mario);
        self->state = mario_jump_good_end;
    }
}

void mario_jump_good_end(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.animDone)
    {
        HERO_STAND(mario);
        self->state = NULL;
        self->drawGroup = 0;
    }
}

/* A target in the air sinks, ever slower, and an enemy it stands on with it; then it goes back to its
 * place. */
void mario_jump_target_sink(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    self->dh += FIXED(0.15);
    if (self->dh < 0)
    {
        self->posZ += self->dh;
        if (target->baseZ == target->posZ)
            target->posZ = target->baseZ + self->dh;
        return;
    }

    if (ACTOR_ACTIVE(self))
    {
        HERO_WALK_HOME(self, FIXED(1));
    }

    self->state = mario_jump_target_return;
}

void mario_jump_target_return(struct Actor *self)
{
    path_step(self);
    if (self->flags.arrived)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}

void mario_jump_target_hit(struct Actor *self)
{
    self->dh = BODY_SPEED_Z_START;
    self->state = mario_jump_target_sink;
}

/* ==========================================================================
 * Luigi
 * ========================================================================== */

u32 luigi_jump_start(struct Actor *self)
{
    START_HERO_ATTACK(self, luigi_jump_step_forward);
    return 1;
}

void luigi_jump_step_forward(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    SET_SPEED_BY_WEIGHT(self, 160, 40);

    effect_spawn_at(EFFECT_JUMP_PUFF, POS_PX(luigi), luigi);
    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, 35, 0);
        path_set_speed(luigi, FIXED(2));
    }

    HERO_WALK(luigi);
    self->state = luigi_jump_arrive;
}

void luigi_jump_arrive(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (luigi->flags.arrived)
    {
        HERO_START_PATH(luigi, 2);
        self->state = luigi_jump_wind_up;
    }
}

void luigi_jump_wind_up(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        HERO_ACT_ONCE(luigi, HERO_WIND_UP);
        self->state = luigi_jump_leap;
    }
}

void luigi_jump_leap(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            JUMP_ON_TOP(luigi, target, 42, FIXED(6.5));
        }

        HERO_ACT_ONCE(luigi, HERO_JUMP);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = luigi_jump_fly;
    }
}

void luigi_jump_fly(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pathEnd;
    s32 pressEnd;
    s32 perFrame;
    s32 result;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;

    path_step(luigi);
    perFrame = luigi->motionStart;
    pressStart -= perFrame * 8;
    pressEnd = perFrame * 4 + pathEnd;
    if (luigi->progress < pressEnd)
        luigi->flags.arrived = 0;

    PRESS_ALONE(luigi, B_BUTTON, pressStart, pressEnd);
    ON_GOOD_PRESS(luigi, pathEnd, pressEnd, luigi_jump_good_hit)
    if (arc_top_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (step_reached(luigi, pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (step_reached(luigi, PATH_END))
    {
        HERO_PLAY_ONCE(luigi, HERO_STOMP, SPRITE_LUIGI);

        if (target->baseZ > PIXELS(8))
        {
            target->target = self;
            if (ACTOR_ACTIVE(target))
                target->state = luigi_jump_target_hit;
        }
    }

    if (!luigi->flags.arrived)
        return;

    play_sound(SE_STOMP, -1);
    SET_HIT_STATUS(luigi, 0, FIXED(1));
    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_STEP(0) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(luigi);
    else
        self->state = luigi_jump_weak_pause;
}

void luigi_jump_weak_pause(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->motionStart = PATH_END;
            luigi->progress = 0;
            luigi->flags.arrived = 0;
        }

        self->state = luigi_jump_weak_bounce;
    }
}

void luigi_jump_weak_bounce(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 56, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 16, FIXED(6));
        }

        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = luigi_jump_weak_land;
    }
}

void luigi_jump_weak_land(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (arc_top_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY_ONCE(luigi, ONLY_ACTION, SPRITE_LUIGI_STUMBLE);
        effect_spawn_at(EFFECT_FALL_FLAT, POS_PX(luigi), luigi);
        self->state = luigi_jump_weak_return;
    }
}

void luigi_jump_weak_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        BROS_RETURN_HOME(mario, luigi, FIXED(3.6));
    }
}

void luigi_jump_good_hit(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *target;
    s32 result;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > PIXELS(8))
    {
        target->target = self;
        if (ACTOR_ACTIVE(target))
            target->state = luigi_jump_target_hit;
    }

    play_sound(SE_HIT, -1);
    SET_HIT_STATUS(luigi, 0, FIXED(1));
    result = bro_attack_hit(luigi, target, 0, 0,
                            HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_STEP(1) | HIT_AS_JUMP | HIT_REACHES |
                                HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(luigi);
    else
        self->state = luigi_jump_good_pause;
}

void luigi_jump_good_pause(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        HERO_START_PATH(luigi, 6);
        self->state = luigi_jump_good_bounce;
    }
}

void luigi_jump_good_bounce(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, HOME_PX(luigi->part), -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 26, FIXED(8.5));
        }

        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = luigi_jump_good_land;
    }
}

void luigi_jump_good_land(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (arc_top_reached(luigi))
    {
        HERO_ACT_ONCE(luigi, HERO_FALL);
        HERO_RETURN_HOME(mario, FIXED(4));
    }

    if (luigi->flags.arrived)
    {
        HERO_ACT_ONCE(luigi, HERO_LAND);
        effect_spawn_at(EFFECT_LANDING, POS_PX(luigi), luigi);
        self->state = luigi_jump_good_end;
    }
}

void luigi_jump_good_end(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.animDone)
    {
        HERO_STAND(luigi);
        self->state = NULL;
        self->drawGroup = 0;
    }
}

void luigi_jump_target_sink(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    self->dh += FIXED(0.15);
    if (self->dh < 0)
    {
        self->posZ += self->dh;
        if (target->baseZ == target->posZ)
            target->posZ = target->baseZ + self->dh;
        return;
    }

    if (ACTOR_ACTIVE(self))
    {
        HERO_WALK_HOME(self, FIXED(1));
    }

    self->state = luigi_jump_target_return;
}

void luigi_jump_target_return(struct Actor *self)
{
    path_step(self);
    if (self->flags.arrived)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}

void luigi_jump_target_hit(struct Actor *self)
{
    self->dh = -FIXED(1.7);
    self->state = luigi_jump_target_sink;
}
