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
    struct ActorPart *data;

    gWorld->brosMove = BROS_BOUNCE;
    gWorld->mode.bits.advance = (gParty->bros[1].hintJump & 1) + (gParty->bros[1].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        path_set_end(mario, data->homeX / 0x100 + 8, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
        path_set_speed(mario, 0x300);
    }

    HERO_REST_AND_END(mario);

    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        path_set_end(luigi, data->homeX / 0x100 - 0x14, data->homeY / 0x100 - 0x10, data->homeZ / 0x100, -1);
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
    s32 end;
    s32 rate;
    s32 leadFar;
    s32 leadMid;
    s32 nearEdge;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(luigi);
    if (arc_mark_reached(luigi))
    {
        play_sound(0x88, -1);
        HERO_PLAY_LOOP(mario, 0, 0x2031);
    }
    rate = luigi->motionStart;
    leadFar = rate * -8 + PATH_END;
    leadMid = PATH_END - rate * 4;
    nearEdge = leadMid;
    end = rate * 10 + PATH_END;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, leadFar, 30, mario, luigi, target);

        PRESS_WINDOW_FORK(luigi, leadMid, end, 0x18, 0, 0x18, 0, 0x2E, 0, 3, 0x2E, 0, mario, luigi, target);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_FORK_MISSED(luigi, end, 0x2E, 0, mario, luigi, target);
        }
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, nearEdge, end))
    {
        if (tmode == TIMING_HIT)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, bounce_bros_good_drop);
            return;
        }
        if (tmode == TIMING_ADVANCED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, bounce_adv_mario_jump);
            return;
        }
    }

    if (step_reached(luigi, leadMid))
    {
        set_cur_flags_both(0x40000000);
        HERO_PLAY_LOOP(luigi, 0, 0x2060);
    }
    if (step_reached(luigi, end))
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
    s32 endStep;
    s32 fullStep;
    s32 rate;
    s32 lead10;
    s32 lead7;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    endStep = 0x4000;
    fullStep = 0x4000;
    path_step(luigi);
    rate = luigi->motionStart;
    lead10 = endStep - rate * 10;
    lead7 = endStep + rate * -7;
    endStep += rate * 5;

    if (luigi->progress < endStep)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead10, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, lead7, endStep, luigi, B_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, endStep, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);

    if (timerMode != TIMING_PENDING && step_in_window(luigi, fullStep, endStep))
    {
        PRESS_HIT(luigi, target, timerMode,
                  HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                      HIT_POPUP_ON_BODY,
                  0, 1, 0x6E3, 0x2E10);
    }

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 8;
        if (mario->sprite->scaleY > 0x100)
            mario->sprite->scaleY = 0x100;
    }

    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    if (step_reached(luigi, PATH_END))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(luigi, 6, 0x2060);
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
            HERO_PLAY_ONCE(luigi, 1, 0x2060);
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
    s32 rate;
    s32 lead4;
    s32 near;
    s32 lead2;
    s32 end;
    s32 tmode;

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

    end = DIV(luigi->ground << 14, luigi->dhStep);
    rate = luigi->motionStart;
    lead4 = end - rate * 4;
    near = end - rate * 2;
    lead2 = near;
    end += rate * 10;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead4, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, near, end, mario, A_BUTTON, 0, -0x22, 1, -0x16, -0x22, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, mario, A_BUTTON, -0x16, -0x22, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, lead2, end) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, bounce_bros_mario_wind_up);
        return;
    }

    if (step_reached(luigi, near) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_ONCE(mario, 1, 0x2031);
    }

    if (luigi->progress >= end)
    {
        HERO_STAND(mario);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = bounce_bros_high_fall;
    }
}

void bounce_bros_high_fall(struct Actor *self)
{
    s32 end;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 rate;
    s32 lead10;
    s32 lead7;
    s32 full;
    s32 tmode;
    u32 hit;
    s32 link;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    path_step(luigi);

    if (step_reached(luigi, end))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(luigi, 7, 0x2060);
    }

    rate = luigi->motionStart;
    lead10 = rate * -10 + PATH_END;
    lead7 = rate * -7 + PATH_END;
    full = PATH_END;
    end = full + rate * 5;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead10, 50, mario, luigi, target);
        PRESS_WINDOW(luigi, lead7, end, luigi, B_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end))
    {
        if (tmode > TIMING_MISSED)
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
        link = resolve_contact_action(luigi, target, 0, 0, hit);
        luigi->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            hero_start_return(luigi);
            return;
        }
        if (tmode > TIMING_MISSED)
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
        HERO_PLAY_ONCE(mario, 2, 0x2031);
        HERO_PLAY_ONCE(luigi, 2, 0x2060);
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

/* step_reached with the early exit going straight to the end. */
static inline u8 step_reached_2(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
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

void bounce_bros_joint_fall(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 near;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    near = PATH_END;
    lead10 = 0x4000;
    end = PATH_END;
    path_accel_step(luigi);
    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;

    if (step_reached(luigi, end))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(mario, 3, 0x2031);
        HERO_PLAY_LOOP(luigi, 3, 0x2060);
    }
    if (step_reached_2(luigi, near))
        set_cur_flags_both(0x40000000);
    if (step_reached(luigi, end))
        set_cur_flags_both(0x40000000);
    gWorld->brosFlags.bits.bothReturn = 1;

    rate = luigi->motionStart;
    lead10 = -(rate * 10) + 0x4000;
    near = PATH_END - rate * 6;
    end = rate * 6 + PATH_END;
    full = PATH_END;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead10, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, near, end, luigi, B_BUTTON, 0x18, 0, 2, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end))
    {
        PRESS_HIT(luigi, target, tmode,
                  HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                      HIT_POPUP_ON_BODY,
                  4, 5, 0x70B, 0x2E47);
    }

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
