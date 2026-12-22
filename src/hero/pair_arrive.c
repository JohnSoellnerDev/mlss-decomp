/* Bounce Bros. (gLuigiBrosAttacks[0]): Luigi jumps on Mario's head and from there on the target. B on Mario's
 * head makes it a high jump; A at the top of that lets Mario jump after him and both dive together. A instead
 * of B on Mario's head starts the advanced form (place_actions.c). */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_arrive.h"
#include "hero/place_actions.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Where on the jump's arc (in progress units, 0x4000 = landing) the mark at total out of dist is. */
static inline s32 arc_mark(s32 dist, s32 total)
{
    return DIV(total << 14, dist);
}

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
    gWorld->mode.bits.advance = (gParty->bros[1].hintJump & 1) + (gParty->bros[1].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, 8, 0x10);
        path_set_speed(mario, 0x300);
    }

    HERO_REST_AND_END(mario);

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, -0x14, -0x10);
        path_set_speed(luigi, 0x400);
    }

    HERO_REST(luigi);

    self->state = bounce_bros_luigi_arrive;
}

void bounce_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        HERO_START_PATH(luigi, 0x10);
        self->state = bounce_bros_get_ready;
    }
}

void bounce_bros_wind_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_ACT_ONCE(luigi, HERO_WIND_UP);
        self->state = bounce_bros_jump;
    }
}

void bounce_bros_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), 0x3C, -1);
            SET_JUMP_ARC(luigi, 0x40, 0x400);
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
    if (arc_mark_reached(luigi))
    {
        play_sound(0x88, -1);
        HERO_PLAY_LOOP(mario, 0, SPRITE_MARIO_BOUNCE);
    }
    perFrame = luigi->motionStart;
    slowStart = perFrame * -8 + PATH_END;
    pressStart = PATH_END - perFrame * 4;
    goOnFrom = pressStart;
    pressEnd = perFrame * 10 + PATH_END;

    if (luigi->progress < pressEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 30, mario, luigi, target);

        PRESS_WINDOW_FORK(luigi, pressStart, pressEnd, 0x18, 0, 0x18, 0, 0x2E, 0, 3, 0x2E, 0, mario, luigi,
                          target);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_FORK_MISSED(luigi, pressEnd, 0x2E, 0, mario, luigi, target);
        }
    }
    ON_FORKED_PRESS(luigi, goOnFrom, pressEnd, bounce_bros_good_drop, bounce_adv_mario_jump)

    if (step_reached(luigi, pressStart))
    {
        set_cur_flags_both(0x40000000);
        HERO_PLAY_LOOP(luigi, 0, SPRITE_LUIGI_BOUNCE);
    }
    if (step_reached(luigi, pressEnd))
        set_cur_flags_both(0x40000000);

    if (luigi->flags.motion.done)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(mario) - 12, -1);
            path_set_accel(luigi, 0, 0x33);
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
    bZ = luigi->posZ / 0x100;
    aTop = mario->ofsZ;
    if (bZ < aTop)
    {
        if (mario->sprite->scaleY == 0x100)
            play_sound(0x7C, -1);
        mario->sprite->scaleY = DIV(bZ << 8, aTop);
    }
    if (luigi->flags.motion.done)
    {
        HERO_ACT_ONCE(luigi, HERO_WIND_UP);
        self->state = bounce_bros_low_jump;
    }
}

void bounce_bros_low_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            JUMP_ON_TOP(luigi, target, 0xE10, 0x3C, 0x600);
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
    pressEnd = 0x4000;
    pathEnd = 0x4000;
    path_step(luigi);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;

    if (luigi->progress < pressEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, pressEnd, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    PRESS_HIT(luigi, pathEnd, pressEnd, target,
              HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              0, 1, 0x6E3, 0x2E10);

    SPRING_BACK(mario, 8);

    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    if (step_reached(luigi, PATH_END))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(luigi, 6, SPRITE_LUIGI_BOUNCE);
    }

    if (luigi->flags.motion.done)
    {
        HERO_RETURN_HOME(mario, 0x300);
        play_sound(0x2B, -1);
        HERO_JUMP_HOME(luigi);
    }
}

/* Actor.mode bits 1-2 are 2 or 4 while the body is on the field */

void bounce_bros_good_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_PX(mario) - 0x10, -1);
        path_set_accel(luigi, 0, 0xB3);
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
    s32 limitA = 0x4000;
    s32 limitB = 0x4000;

    path_accel_step(luigi);
    z = luigi->posZ / 0x100;
    ofsZ = mario->ofsZ;
    if (z < ofsZ)
    {
        if (mario->sprite->scaleY == 0x100)
        {
            play_sound(0x7C, -1);
            HERO_PLAY_ONCE(luigi, 1, SPRITE_LUIGI_BOUNCE);
        }
        mario->sprite->scaleY = DIV(z << 8, ofsZ);
    }
    if (step_reached(luigi, limitA))
        set_cur_flags_both(0x40000000);
    if (step_reached(luigi, limitB))
        set_cur_flags_both(0x40000000);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2F7D, POS_PX(luigi), luigi);
        self->state = bounce_bros_high_jump;
    }
}

void bounce_bros_high_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            JUMP_ON_TOP(luigi, target, 0x2710, 0x64, 0x600);
        }
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_high_rise;
    }
}

/* step_reached without the clamps, for a mark already in range. */
static inline u8 step_reached_in_range(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (a->timer > x)
    {
        r = 0;
        goto done;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
    r = 0;
done:
    return r;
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

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY > 0xFF)
        {
            mario->sprite->scaleY = 0x100;
            if (ACTOR_ACTIVE(mario))
            {
                path_set_end(mario, ((target->baseX + mario->baseX) / 0x100 + target->ofsX) / 2,
                             ((target->baseY + mario->baseY) / 0x100 + target->ofsY) / 2, 0, -1);
                path_set_speed(mario, 0x400);
            }
            HERO_REST_AND_END(mario);
        }
    }

    if (step_reached_in_range(luigi, arc_mark(luigi->dhStep, luigi->ground)) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    pressEnd = DIV(luigi->ground << 14, luigi->dhStep);
    perFrame = luigi->motionStart;
    slowStart = pressEnd - perFrame * 4;
    pressStart = pressEnd - perFrame * 2;
    goOnFrom = pressStart;
    pressEnd += perFrame * 10;

    if (luigi->progress < pressEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, pressStart, pressEnd, mario, A_BUTTON, 0, -0x22, 1, -0x16, -0x22, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, pressEnd, mario, A_BUTTON, -0x16, -0x22, mario, luigi, target);
    }
    ON_GOOD_PRESS(luigi, goOnFrom, pressEnd, bounce_bros_mario_wind_up)

    if (step_reached(luigi, pressStart) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_ONCE(mario, 1, SPRITE_MARIO_BOUNCE);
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
    s32 full;
    s32 result;
    u32 hit;
    s32 link;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);

    if (step_reached(luigi, pressEnd))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(luigi, 7, SPRITE_LUIGI_BOUNCE);
    }

    perFrame = luigi->motionStart;
    slowStart = perFrame * -10 + PATH_END;
    pressStart = perFrame * -7 + PATH_END;
    full = PATH_END;
    pressEnd = full + perFrame * 5;

    if (luigi->progress < pressEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 50, mario, luigi, target);
        PRESS_WINDOW(luigi, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, pressEnd, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    result = TIMING_RESULT(luigi);

    if (result != TIMING_PENDING && step_in_window(luigi, full, pressEnd))
    {
        if (result > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
        }
        else
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
        }
        luigi->statusExtra = 0x100;
        link = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            hero_start_return(luigi);
            return;
        }
        if (result > TIMING_MISSED)
            effect_spawn_at(0x2E29, POS_PX(luigi), target);
        else
            effect_spawn_at(0x6F7, POS_PX(luigi), target);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        luigi->flags.bits.absTarget = 1;
    }

    if (!luigi->flags.motion.done)
        return;

    HERO_RETURN_HOME(mario, 0x300);
    play_sound(0x2B, -1);
    HERO_JUMP_HOME(luigi);
}

void bounce_bros_mario_jump(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x2FAC, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(luigi), AIM_Y(luigi), luigi->baseZ / 0x100, -1);
            path_set_accel(mario, 0x600, 0);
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
    if (mario->flags.motion.done)
    {
        play_sound(0xAE, -1);
        HERO_PLAY_ONCE(mario, 2, SPRITE_MARIO_BOUNCE);
        HERO_PLAY_ONCE(luigi, 2, SPRITE_LUIGI_BOUNCE);
        self->state = bounce_bros_joint_dive;
    }
}

void bounce_bros_joint_dive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xA7, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(target), -1);
            path_set_accel(luigi, 0, 0x200);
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
    slowStart = 0x4000;
    pressEnd = PATH_END;
    path_accel_step(luigi);
    PUT_AT_ACTOR(mario, luigi);

    if (step_reached(luigi, pressEnd))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(mario, 3, SPRITE_MARIO_BOUNCE);
        HERO_PLAY_LOOP(luigi, 3, SPRITE_LUIGI_BOUNCE);
    }
    if (step_reached_byte(luigi, pressStart))
        set_cur_flags_both(0x40000000);
    if (step_reached(luigi, pressEnd))
        set_cur_flags_both(0x40000000);
    gWorld->brosFlags.bits.bothReturn = 1;

    perFrame = luigi->motionStart;
    slowStart = -(perFrame * 10) + 0x4000;
    pressStart = PATH_END - perFrame * 6;
    pressEnd = perFrame * 6 + PATH_END;
    pathEnd = PATH_END;

    if (luigi->progress < pressEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, slowStart, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, pressStart, pressEnd, luigi, B_BUTTON, 0x18, 0, 2, -0x2A, 0, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, pressEnd, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    PRESS_HIT(luigi, pathEnd, pressEnd, target,
              HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                  HIT_POPUP_ON_BODY,
              4, 5, 0x70B, 0x2E47);

    gWorld->brosFlags.bits.bothReturn = 0;
    if (luigi->flags.motion.done)
        self->state = bounce_bros_joint_return;
}

void bounce_bros_joint_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_JUMP_HOME(mario);
        play_sound(0x2B, -1);
        HERO_JUMP_HOME(luigi);
    }
}
