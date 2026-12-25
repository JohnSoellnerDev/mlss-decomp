/* Bounce Bros. (gLuigiBrosAttacks[0]): Luigi jumps on Mario's head and from there on the target. In the
 * advanced form Mario joins him in the air, and each of them can take an enemy of his own. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/bounce_bros.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* ==========================================================================
 * The normal form
 * ========================================================================== */

/* The first state of the attack */
u32 bounce_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, bounce_bros_line_up);
    return 1;
}

void bounce_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_BOUNCE;
    gWorld->mode.advance =
        (gParty->bros[PARTY_LUIGI].hintJump & 1) + (gParty->bros[PARTY_LUIGI].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, 8, 16);
        path_set_speed(mario, FIXED(3));
    }

    HERO_WALK_AND_END(mario);

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, -20, -16);
        path_set_speed(luigi, FIXED(4));
    }

    HERO_WALK(luigi);

    self->state = bounce_bros_luigi_arrive;
}

void bounce_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        HERO_START_PATH(luigi, 16);
        self->state = bounce_bros_get_ready;
    }
}

void bounce_bros_wind_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_ACT_ONCE(luigi, HERO_WIND_UP);
        self->state = bounce_bros_jump;
    }
}

void bounce_bros_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), 60, -1);
            SET_JUMP_ARC(luigi, 64, FIXED(4));
        }

        HERO_ACT_ONCE(luigi, HERO_JUMP);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_over_mario;
    }
}

/* Luigi comes down on Mario: B for the high jump, A for the advanced form. */
void bounce_bros_over_mario(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_step(luigi);
    if (arc_top_reached(luigi))
    {
        play_sound(SE_WIND_UP, -1);
        HERO_PLAY_LOOP(mario, MARIO_BOUNCE_TOSS, SPRITE_MARIO_BOUNCE);
    }

    perFrame = luigi->motionStart;
    slowStart = perFrame * -8 + PATH_END;
    pressStart = PATH_END - perFrame * 4;
    goOnFrom = pressStart;
    pressEnd = perFrame * 10 + PATH_END;

    if (luigi->progress < pressEnd)
        luigi->flags.arrived = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 30, mario, luigi, target);

        PRESS_WINDOW_FORK(luigi, pressStart, pressEnd, 24, 0, 24, 0, 46, 0, WORD_OK, 46, 0, mario, luigi,
                          target);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_FORK_MISSED(luigi, pressEnd, 46, 0, mario, luigi, target);
        }
    }

    ON_FORKED_PRESS(luigi, goOnFrom, pressEnd, bounce_bros_good_drop, bounce_adv_mario_jump)

    if (step_reached(luigi, pressStart))
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        HERO_PLAY_LOOP(luigi, LUIGI_BOUNCE_FLAP, SPRITE_LUIGI_BOUNCE);
    }

    if (step_reached(luigi, pressEnd))
        battle_raise_events(BATTLE_EVENT_CUE);

    if (luigi->flags.arrived)
    {
        play_sound(SE_SWING, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(mario) - 12, -1);
            path_set_accel(luigi, 0, FIXED(0.2));
        }

        HERO_ACT_ONCE(luigi, HERO_FALL);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_weak_land;
    }
}

/* Without a press Luigi sinks in and Mario is pressed flat. */
void bounce_bros_weak_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 bZ;
    s32 aTop;

    path_accel_step(luigi);
    bZ = TO_PIXELS(luigi->posZ);
    aTop = mario->ofsZ;
    if (bZ < aTop)
    {
        if (mario->sprite->scaleY == FIXED(1))
            play_sound(SE_SOFT_LANDING, -1);
        mario->sprite->scaleY = DIV(bZ << 8, aTop);
    }

    if (luigi->flags.arrived)
    {
        HERO_ACT_ONCE(luigi, HERO_WIND_UP);
        self->state = bounce_bros_low_jump;
    }
}

void bounce_bros_low_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            JUMP_ON_TOP(luigi, target, 60, FIXED(6));
        }

        HERO_ACT_ONCE(luigi, HERO_JUMP);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_low_fly;
    }
}

void bounce_bros_low_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;

    TIMED_PRESS(luigi, slowStart, 30, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GOOD, -42, 0, mario,
                luigi, target);
    PRESS_HIT(luigi, pathEnd, pressEnd, target,
              HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              0, 1, EFFECT_WEAK_HIT, EFFECT_GOOD_HIT);

    SPRING_BACK(mario, 8);

    if (arc_top_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (step_reached(luigi, PATH_END))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_BOUNCE_LOW_JUMP, SPRITE_LUIGI_BOUNCE);
    }

    if (luigi->flags.arrived)
    {
        HERO_RETURN_HOME(mario, FIXED(3));
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_HOME(luigi);
    }
}

void bounce_bros_good_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_PX(mario) - 16, -1);
        path_set_accel(luigi, 0, FIXED(0.7));
    }

    HERO_ACT_ONCE(luigi, HERO_FALL);
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = bounce_bros_good_land;
}

void bounce_bros_good_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 z;
    s32 ofsZ;
    s32 limitA = PATH_END;
    s32 limitB = PATH_END;

    path_accel_step(luigi);
    z = TO_PIXELS(luigi->posZ);
    ofsZ = mario->ofsZ;
    if (z < ofsZ)
    {
        if (mario->sprite->scaleY == FIXED(1))
        {
            play_sound(SE_SOFT_LANDING, -1);
            HERO_PLAY_ONCE(luigi, LUIGI_BOUNCE_LAND, SPRITE_LUIGI_BOUNCE);
        }

        mario->sprite->scaleY = DIV(z << 8, ofsZ);
    }

    if (step_reached(luigi, limitA))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (step_reached(luigi, limitB))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (luigi->flags.arrived)
    {
        effect_spawn_at(EFFECT_ON_BRO, POS_PX(luigi), luigi);
        self->state = bounce_bros_high_jump;
    }
}

void bounce_bros_high_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            JUMP_ON_TOP(luigi, target, 100, FIXED(6));
        }

        HERO_ACT_ONCE(luigi, HERO_JUMP);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_high_rise;
    }
}

/* Mario springs back to his size and walks half the way to the target; A at the top of Luigi's jump makes him
 * follow. */
void bounce_bros_high_rise(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(luigi);

    if (mario->sprite->scaleY < FIXED(1))
    {
        mario->sprite->scaleY += FIXED(0.0625);
        if (mario->sprite->scaleY >= FIXED(1))
        {
            mario->sprite->scaleY = FIXED(1);

            if (ACTOR_ACTIVE(mario))
            {
                path_set_end(mario, (TO_PIXELS(target->baseX + mario->baseX) + target->ofsX) / 2,
                             (TO_PIXELS(target->baseY + mario->baseY) + target->ofsY) / 2, 0, -1);
                path_set_speed(mario, FIXED(4));
            }

            HERO_WALK_AND_END(mario);
        }
    }

    if (arc_top_reached_byte(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    pressEnd = DIV(luigi->arcBend << 14, luigi->dhStep);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 4;
    pressStart = pressEnd - perFrame * 2;
    goOnFrom = pressStart;
    pressEnd += perFrame * 10;

    TIMED_PRESS(luigi, slowStart, 30, pressStart, pressEnd, mario, A_BUTTON, 0, -34, WORD_GOOD, -22, -34,
                mario, luigi, target);
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, bounce_bros_mario_wind_up)

    if (step_reached(luigi, pressStart) && ACTOR_ACTIVE(mario))
    {
        PLAY_SPRITE_ONCE(mario, MARIO_BOUNCE_LEAP, SPRITE_MARIO_BOUNCE);
    }

    if (luigi->progress >= pressEnd)
    {
        HERO_STAND(mario);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_high_fall;
    }
}

void bounce_bros_high_fall(struct Actor *self)
{
    s32 pressEnd;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 pathEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);

    if (step_reached(luigi, pressEnd))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_BOUNCE_HIGH_JUMP, SPRITE_LUIGI_BOUNCE);
    }

    perFrame = luigi->motionStart;
    slowStart = PATH_END + perFrame * -10;
    pressStart = PATH_END + perFrame * -7;
    pathEnd = PATH_END;
    pressEnd = pathEnd + perFrame * 5;

    TIMED_PRESS(luigi, slowStart, 50, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GOOD, -42, 0, mario,
                luigi, target);
    PRESS_HIT(luigi, pathEnd, pressEnd, target,
              HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              2, 3, EFFECT_WEAK_HIT_2, EFFECT_GOOD_HIT_2);

    if (!luigi->flags.arrived)
        return;

    HERO_RETURN_HOME(mario, FIXED(3));
    play_sound(SE_BRO_JUMP, -1);
    HERO_JUMP_HOME(luigi);
}

void bounce_bros_mario_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        effect_spawn_at(EFFECT_LEAP, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(luigi), AIM_Y(luigi), TO_PIXELS(luigi->baseZ), -1);
            path_set_accel(mario, FIXED(6), 0);
        }

        HERO_ACT_ONCE(mario, HERO_JUMP);
        self->state = bounce_bros_mario_join;
    }
}

void bounce_bros_mario_join(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_accel_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_TAKE_HOLD, -1);
        HERO_PLAY_ONCE(mario, BOUNCE_PAIR_JOIN, SPRITE_MARIO_BOUNCE);
        HERO_PLAY_ONCE(luigi, BOUNCE_PAIR_JOIN, SPRITE_LUIGI_BOUNCE);
        self->state = bounce_bros_joint_dive;
    }
}

void bounce_bros_joint_dive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_DIVE, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            path_set_accel(luigi, 0, FIXED(2));
        }

        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_joint_fall;
    }
}

void bounce_bros_joint_fall(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pressStart;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    slowStart = PATH_END;
    pressEnd = PATH_END;
    path_accel_step(luigi);
    PUT_AT_ACTOR(mario, luigi);

    if (step_reached(luigi, pressEnd))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY_LOOP(mario, BOUNCE_PAIR_BOUNCE, SPRITE_MARIO_BOUNCE);
        HERO_PLAY_LOOP(luigi, BOUNCE_PAIR_BOUNCE, SPRITE_LUIGI_BOUNCE);
    }

    if (step_reached_byte(luigi, pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (step_reached(luigi, pressEnd))
        battle_raise_events(BATTLE_EVENT_CUE);

    gWorld->brosFlags.bothReturn = 1;

    perFrame = luigi->motionStart;
    slowStart = -(perFrame * 10) + PATH_END;
    pressStart = PATH_END - perFrame * 6;
    pressEnd = perFrame * 6 + PATH_END;
    pathEnd = PATH_END;

    TIMED_PRESS(luigi, slowStart, 30, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GREAT, -42, 0, mario,
                luigi, target);
    PRESS_HIT(luigi, pathEnd, pressEnd, target,
              HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              4, 5, EFFECT_WEAK_HIT_3, EFFECT_GOOD_HIT_3);

    gWorld->brosFlags.bothReturn = 0;
    if (luigi->flags.arrived)
        self->state = bounce_bros_joint_return;
}

void bounce_bros_joint_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_JUMP_HOME(mario);
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_HOME(luigi);
    }
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void bounce_adv_mario_jump(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    s32 ofsZ;

    gWorld->mode.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    actor_load_touch_box(mario, 0);
    play_sound(SE_BRO_JUMP, -1);

    if (ACTOR_ACTIVE(mario))
    {
        ofsZ = -mario->boxMaxZ;
        path_set_end(mario, AIM_X(luigi), AIM_Y(luigi), TO_PIXELS(luigi->baseZ) + ofsZ, -1);
        path_set_speed(mario, FIXED(3));
    }

    HERO_ACT_ONCE(mario, HERO_JUMP);
    self->state = bounce_adv_mario_join;
}

void bounce_adv_mario_join(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 x;
    s32 y;
    s32 z;

    path_step(mario);
    if (mario->flags.arrived)
    {
        HERO_PLAY_ONCE(mario, BOUNCE_PAIR_JOIN, SPRITE_MARIO_BOUNCE);
        HERO_PLAY_ONCE(luigi, BOUNCE_PAIR_JOIN, SPRITE_LUIGI_BOUNCE);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) + 16, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 4, FIXED(6));
        }

        x = luigi->posX;
        mario->posX = x;
        y = luigi->posY;
        mario->posY = y;
        z = luigi->posZ;
        mario->posZ = z;
        effect_spawn_at(EFFECT_ON_BRO, TO_PIXELS(x), TO_PIXELS(y), TO_PIXELS(z), mario);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);

        self->state = bounce_adv_land;
    }
}

void bounce_adv_land(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = pressEnd;

    path_step(luigi);
    PUT_AT_ACTOR(mario, luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd + perFrame * -10;
    pressStart = pressEnd + perFrame * -6;
    pressEnd += perFrame * 8;

    TIMED_PRESS(luigi, slowStart, 20, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GOOD, 46, 0, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, pathEnd, pressEnd, bounce_adv_split)

    if (step_reached(luigi, PATH_END))
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY_ONCE(mario, BOUNCE_PAIR_BOUNCE, SPRITE_MARIO_BOUNCE);
        HERO_PLAY_ONCE(luigi, BOUNCE_PAIR_BOUNCE, SPRITE_LUIGI_BOUNCE);
    }

    if (luigi->flags.arrived)
        self->state = bounce_adv_joint_jump;
}

void bounce_adv_joint_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_PAIR_JUMP, -1);
        HERO_PLAY_ONCE(mario, BOUNCE_PAIR_JUMP, SPRITE_MARIO_BOUNCE);

        HERO_PLAY_ONCE(luigi, BOUNCE_PAIR_JUMP, SPRITE_LUIGI_BOUNCE);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            JUMP_ON_TOP(luigi, target, 42, FIXED(8));
        }

        self->state = bounce_adv_joint_fly;
    }
}

void bounce_adv_joint_fly(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    PUT_AT_ACTOR(mario, luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY_ONCE(mario, BOUNCE_PAIR_FALL, SPRITE_MARIO_BOUNCE);
        HERO_PLAY_ONCE(luigi, BOUNCE_PAIR_FALL, SPRITE_LUIGI_BOUNCE);
        self->state = bounce_adv_joint_hit;
    }
}

void bounce_adv_joint_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    if (luigi->sprite->flags.animDone)
    {
        gWorld->brosFlags.bothReturn = 1;
        SET_HIT_STATUS(mario, 0, FIXED(1));
        result = bro_attack_hit(mario, target, 0, 0,
                                HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;

        if (result == ATTACK_ON_SPIKES)
        {
            hero_start_return(mario);
            return;
        }

        SPAWN_HIT_EFFECT(EFFECT_GOOD_HIT_3, target);
        gWorld->brosFlags.bothReturn = 0;
        play_sound(SE_BRO_JUMP, -1);

        HERO_JUMP_HOME_BY(mario, TO_PIXELS(mario->baseZ) + 16, FIXED(7), hero_crouch_and_jump);
        HERO_JUMP_HOME_BY(luigi, TO_PIXELS(luigi->baseZ) + 16, FIXED(7), hero_crouch_and_jump);
    }
}

void bounce_adv_split(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (ACTOR_ACTIVE(mario))
        mario->state = bounce_adv_mario_aim;

    play_sound(SE_BRO_JUMP, -1);
    gWorld->mode.pressOpen = A_BUTTON | B_BUTTON;

    HERO_PLAY_LOOP(luigi, HERO_FLIP, SPRITE_LUIGI);
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_PX(target), -1);
        JUMP_ON_TOP(luigi, target, 32, FIXED(8));
    }

    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = bounce_adv_luigi_fly;
}

/* Should the target be gone meanwhile, Luigi just comes down. */
void bounce_adv_luigi_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);

    if (target->mode.side == SIDE_OUT)
    {
        body_speed_reset(mario, luigi, target);
        bros_undim_background();
        if (ACTOR_ACTIVE(luigi))
            luigi->state = bounce_adv_luigi_drop;
        return;
    }

    pathEnd = PATH_END;
    perFrame = luigi->motionStart;
    slowStart = pathEnd + perFrame * -12;
    pressStart = pathEnd + perFrame * -8;
    pressEnd -= perFrame * -2;

    TIMED_PRESS(luigi, slowStart, 20, pressStart, pressEnd, luigi, B_BUTTON, 24, 0, WORD_GREAT, 46, 0, mario,
                luigi, target);
    PRESS_HIT(luigi, pathEnd, pressEnd, target,
              HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              7, 8, EFFECT_WEAK_HIT, EFFECT_GOOD_HIT_2);

    if (luigi->flags.arrived)
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY_ONCE(luigi, HERO_STOMP, SPRITE_LUIGI);
        self->state = bounce_adv_luigi_return;
    }
}

void bounce_adv_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        HERO_PLAY_ONCE(luigi, HERO_FLIP_OFF, SPRITE_LUIGI);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, HOME_PX(luigi->part), -1);
            SET_JUMP_ARC(luigi, TO_PIXELS(luigi->baseZ) + 32, FIXED(7));
        }

        self->state = bounce_adv_luigi_land;
    }
}

void bounce_adv_luigi_drop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *sprite;
    s16 *jumpX;
    s32 mirror;

    path_jump_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, FIXED(4));
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_WALK(luigi);

            sprite = luigi->sprite;
            mirror = 0;
            jumpX = &PATH_ENDS(luigi->targetX)->from;
            if (!(jumpX[0] < jumpX[1]))
                mirror = 1;
            sprite->oam.flipX = mirror;

            luigi->sprite->flags.mode = ANIM_LOOP;
        }

        HERO_END(luigi);
    }
}

/* Any enemy but Luigi's target, or that one if it is alone */
void bounce_adv_mario_aim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct ActorPart *enemy;
    u32 candidates = 0;
    s32 index;

    for (index = 0; index < 6; index++)
    {
        enemy = gWorld->slots[index];
        if (enemy->body.mode.side == SIDE_ENEMY && !enemy->attackFlags.untargetable &&
            enemy != self->target->part)
        {
            candidates++;
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
    }

    self->target = target;
    play_sound(SE_BRO_JUMP, -1);

    HERO_PLAY_LOOP(mario, HERO_FLIP, SPRITE_MARIO);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, AIM_PX(target), -1);
        JUMP_ON_TOP(mario, target, 42, FIXED(5));
    }

    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = bounce_adv_mario_fly;
}

void bounce_adv_mario_fly(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(mario);

    if (target->mode.side == SIDE_OUT)
    {
        body_speed_reset(mario, luigi, target);
        bros_undim_background();
        if (ACTOR_ACTIVE(mario))
            mario->state = bounce_adv_mario_drop;
        return;
    }

    pathEnd = PATH_END;
    perFrame = mario->motionStart;
    slowStart = pathEnd + perFrame * -12;
    pressStart = pathEnd + perFrame * -8;
    pressEnd -= perFrame * -2;

    TIMED_PRESS(mario, slowStart, 20, pressStart, pressEnd, mario, A_BUTTON, 24, 0, WORD_GREAT, 46, 0, mario,
                luigi, target);
    PRESS_HIT(mario, pathEnd, pressEnd, target,
              HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              9, 10, EFFECT_WEAK_HIT, EFFECT_GOOD_HIT_2);

    if (mario->flags.arrived == 0)
        return;

    play_sound(SE_BUMP, -1);
    HERO_PLAY_ONCE(mario, HERO_STOMP, SPRITE_MARIO);
    self->state = bounce_adv_mario_return;
}

void bounce_adv_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_ONCE(mario, HERO_FLIP_OFF, SPRITE_MARIO);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, HOME_PX(mario->part), -1);
            SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 32, FIXED(7));
        }

        self->state = bounce_adv_mario_land;
    }
}

void bounce_adv_mario_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_jump_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);

        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, FIXED(4));
        }

        HERO_WALK_AND_END(mario);
    }
}

void bounce_adv_mario_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY_ONCE(mario, HERO_LAND_KNEELING, SPRITE_MARIO);
        self->state = bounce_adv_mario_end;
    }
}

void bounce_adv_luigi_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY_ONCE(luigi, HERO_LAND, SPRITE_LUIGI);
        self->state = bounce_adv_luigi_end;
    }
}

/* ==========================================================================
 * Short steps of both forms
 * ========================================================================== */

void bounce_bros_mario_wind_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    HERO_ACT_ONCE(mario, HERO_WIND_UP);
    self->state = bounce_bros_mario_jump;
}

void bounce_bros_get_ready(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        HERO_PLAY_ONCE(luigi, ONLY_ACTION, SPRITE_LUIGI_GET_READY);
        self->state = bounce_bros_wind_up;
    }
}

void bounce_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
    {
        HERO_STAND(luigi);
        self->state = bounce_bros_wait_mario;
    }
}

void bounce_adv_mario_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        PLAY_SPRITE(mario, HERO_STAND, OWN_SPRITE);
        mario->sprite->oam.flipX = 0;
        mario->sprite->flags.mode = ANIM_LOOP;
        mario->state = NULL;
    }
}

void bounce_adv_luigi_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        PLAY_SPRITE(luigi, HERO_STAND, OWN_SPRITE);
        luigi->sprite->oam.flipX = 0;
        luigi->sprite->flags.mode = ANIM_LOOP;
        luigi->state = NULL;
    }
}
