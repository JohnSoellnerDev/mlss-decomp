/* Splash Bros. (gMarioBrosAttacks[0]), first part: Mario jumps on Luigi's head and from there high up; Luigi
 * joins him on the B button. The rest is in bros_walk_partner.c. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "hero/bros_timing.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "gfx/model_parts.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

s32 splash_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, splash_bros_line_up);
    return 1;
}

void splash_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *data;

    gWorld->brosMove = 0;
    gWorld->mode.bits.advance = (gParty->bros[0].hintJump & 1) + (gParty->bros[0].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        place_targets(luigi, data->homeX / 0x100 + 20, data->homeY / 0x100 - 16, data->homeZ / 0x100, -1);
        set_motion_start(luigi, 0x300);
    }

    HERO_REST_AND_END(luigi);

    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        place_targets(mario, data->homeX / 0x100 - 34, data->homeY / 0x100 + 16, data->homeZ / 0x100, -1);
        set_motion_start(mario, 0x400);
    }

    HERO_REST(mario);

    self->state = splash_bros_mario_arrive;
}

void splash_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        HERO_START_PATH(mario, 0x10);
        self->state = splash_bros_wind_up;
    }
}

void splash_bros_wind_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x88, -1);
        HERO_PLAY_ONCE(mario, 0, 0x202F);
        HERO_PLAY_ONCE(luigi, 0, 0x205F);
        self->state = splash_bros_leap;
    }
}

void splash_bros_leap(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    u16 height;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_PX(luigi) - 12, -1);
            height = 0x2F;
            mario->arcHeight = height;
            set_motion_offsets(mario, 0x466);
        }
        HERO_PLAY_ONCE(mario, 0xE, 0x2030);
        mario->work.press.hits = 0;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_land_on_luigi;
    }
}

/* Mario falls on Luigi's head and squeezes him; A on time takes him high up. */
void splash_bros_land_on_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 lead8;
    s32 near;
    s32 full;
    s32 rate;
    s32 end;
    s32 tmode;
    s32 ofs;
    u8 sprFlags;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    near = PATH_END;
    full = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    lead8 = near - (rate << 3);
    near -= rate << 2;
    end = rate * 6 + 0x4000;

    if (mario->progress < end)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead8, 20, mario, luigi, target);
        PRESS_WINDOW(mario, near, end, mario, A_BUTTON, 0x18, 0, 3, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, end, mario, A_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);
    if (tmode != TIMING_PENDING && step_in_window(mario, full, end) && tmode == TIMING_HIT)
    {
        if (mario->work.press.hits == 0)
            effect_spawn_at(0x2F7D, POS_PX(mario), mario);
        mario->work.press.hits = 1;
    }

    if (step_reached(mario, lead8))
        set_cur_flags_both(0x40000000);
    if (step_reached(mario, near))
        set_cur_flags_both(0x40000000);
    if (step_reached(mario, PATH_END))
    {
        play_sound(0x7C, -1);
        sprite_set_action(mario, 1, 0x2030, 0);
        sprFlags = mario->sprite->flags.byte;
        mario->sprite->flags.byte = sprFlags | 0x10;
    }

    ofs = luigi->ofsZ - 9;
    if (mario->posZ < mario->baseZ && mario->posZ < luigi->posZ + (ofs << 8))
        luigi->sprite->scaleY = DIV(mario->posZ, ofs);

    if (mario->flags.motion.done)
        self->state = splash_bros_spring;
}

/* Luigi stretches again. Without the press Mario only gets a low jump onto the target out of it. */
void splash_bros_spring(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->scaleY <= 255)
    {
        luigi->sprite->scaleY += 0x10;
        if (luigi->sprite->scaleY <= 255)
            return;
        luigi->sprite->scaleY = 0x100;
    }
    luigi->sprite->scaleY = 0x100;
    if (mario->work.press.hits == 1)
    {
        if (ACTOR_ACTIVE(mario))
            mario->state = splash_bros_soar;
        return;
    }
    mario->sprite->flags.bits.hold = 0;
    mario->sprite->animSpeed = 8;
    mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        // Land on the target's target position (8.8 fixed point, rounded toward 0).
        place_targets(mario, AIM_PX(target), -1);
        // The target's top: its own z offset if it is its object's main self, else its frame's.
        JUMP_ON_TOP(mario, target, 0xE10, 0x3C, 0x566);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = splash_bros_low_drop;
}

void splash_bros_low_drop(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepFull;
    s32 rate;
    s32 lead10;
    s32 lead7;
    u32 hit;
    s32 linked;
    s32 timingMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepFull = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    lead10 = stepEnd - rate * 10;
    lead7 = stepEnd + rate * -7;
    stepEnd += rate * 5;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead10, 30, mario, luigi, target);
        PRESS_WINDOW(mario, lead7, stepEnd, mario, A_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    timingMode = TIMING_RESULT(mario);

    if (timingMode != TIMING_PENDING && step_in_window(mario, stepFull, stepEnd))
    {
        if (timingMode > TIMING_MISSED)
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            SET_HIT_STATUS(mario, 0, 0x100);
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            SET_HIT_STATUS(mario, 0, 0x100);
        }
        linked = resolve_contact_action(mario, target, 0, 0, hit);
        mario->count++;
        if (!(hit & HIT_PIERCES) && linked == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (timingMode > TIMING_MISSED)
            effect_spawn_at(0x2E10, POS_PX(mario), target);
        else
            effect_spawn_at(0x6E3, POS_PX(mario), target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (step_reached(mario, PATH_END))
    {
        play_sound(0x63, -1);
        HERO_PLAY_LOOP(mario, 2, 0x2030);
    }

    if (mario->flags.motion.done)
        self->state = splash_bros_low_return;
}

void splash_bros_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(luigi, 0x300);
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, HOME_PX(mario->part), -1);
            // The arc peaks 0x28 above the target height.
            mario->arcHeight = mario->baseZ / 0x100 + 0x28;
            set_motion_offsets(mario, 0x7CC);
        }
        if (ACTOR_ACTIVE(mario))
        {
            mario->state = NULL;
            start_action_4(mario);
        }
    }
}

void splash_bros_soar(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
    {
        luigi->state = splash_bros_luigi_walk;
    }
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        // A's own target position (8.8 fixed point, rounded toward 0) plus its offsets.
        place_targets(mario, AIM_X(mario), AIM_Y(mario), 0, -1);
        // The arc peaks 0x32 above the target height.
        mario->arcHeight = mario->baseZ / 0x100 + 0x32;
        set_motion_offsets(mario, 0x800);
    }
    HERO_PLAY_LOOP(mario, 3, 0x2030);
    self->state = splash_bros_reach_top;
}

void splash_bros_reach_top(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (arc_mark_reached(mario))
    {
        play_sound(0x62, -1); /* plays sound 0x62 */
        HERO_START_PATH(mario, 12);
        self->state = splash_bros_glide;
    }
}

void splash_bros_glide(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 z;
    u16 arcHeight;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            z = mario->posZ / 0x100;
            place_targets(mario, AIM_X(target), AIM_Y(target), z, -1);
            arcHeight = 0x28;
            mario->arcHeight = arcHeight;
            set_motion_offsets(mario, 0x533);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_over_target;
    }
}

/* Mario floats over to the target. B brings Luigi up to him, A (once the advanced form is known) takes Mario
 * back to Luigi, without a press he drops alone. */
void splash_bros_over_target(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 rate;
    s32 lead13;
    s32 lead10;
    s32 windowStart;
    s32 timingMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(mario);
    stepEnd = DIV(mario->ground << 14, mario->dhStep);
    rate = mario->motionStart;
    lead13 = stepEnd - ((((rate << 1) + rate) << 2) + rate);
    lead10 = stepEnd - rate * 10;
    windowStart = lead10;
    stepEnd += rate << 3;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        if (step_reached(mario, lead13))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_30(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario, lead10, stepEnd))
        {
            set_body_part(luigi, 2, 0, -0x24, 0);
            if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
                set_body_part(mario, 1, 0, -0x24, 0);
            else if (gWorld->mode.bits.advance == ADVANCE_HINT)
                set_body_part(mario, 0xFF000000, 0, -0x24, 0);
            if (gWorld->mode.bits.advance != ADVANCE_NONE && (gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                body_set_pose(7, mario, 0x16, 0);
                obj_free_parts(luigi);
                obj_free_parts(mario);
                press_mark_a_done();
                if (!press_b_open())
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(mario, TIMING_OTHER_BUTTON);
            }
            else if ((gSys.keys[1].pressed & B_BUTTON) != 0)
            {
                body_set_pose(1, luigi, 0x16, 0);
                obj_free_parts(luigi);
                obj_free_parts(mario);
                press_mark_b_done();
                if (!press_a_open())
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(mario, TIMING_HIT);
            }
        }

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (step_reached(mario, stepEnd))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(mario, TIMING_MISSED);
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(luigi);
                obj_free_parts(mario);
            }
            else if (mario->progress <= stepEnd && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
            {
                press_mark_b_done();
                if (!press_a_open())
                {
                    SET_TIMING_RESULT(mario, TIMING_MISSED);
                    obj_free_parts(mario);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                    body_set_pose(6, luigi, 0x16, 0);
                }
            }
        }
    }
    timingMode = TIMING_RESULT(mario);

    if (timingMode != TIMING_PENDING && step_in_window(mario, windowStart, stepEnd))
    {
        if (timingMode == TIMING_HIT)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, splash_bros_luigi_join);
            return;
        }
        if (timingMode == TIMING_OTHER_BUTTON)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, splash_adv_turn_back);
            return;
        }
    }

    if (step_reached(mario, lead10))
    {
        set_cur_flags_both(0x40000000);
        luigi->sprite->flags.bits.hold = 0;
    }
    if (step_reached(mario, stepEnd))
        luigi->sprite->flags.bits.hold = 1;

    if (mario->flags.motion.done)
    {
        HERO_START_PATH(mario, 0x10);
        effect_spawn_at(0, POS_PX(mario), mario);
        self->state = splash_bros_solo_dive_start;
    }
}

void splash_bros_solo_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_PX(target), -1);
            set_motion_speed_aux(mario, 0, 0xC0);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_solo_dive;
    }
}

void splash_bros_solo_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepFull;
    s32 rate;
    s32 leadNear;
    s32 leadFar;
    s32 timerMode;
    u32 hit;
    s32 linkResult;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepFull = PATH_END;
    step_motion_scaled(mario);
    rate = mario->motionStart;
    leadNear = stepEnd - rate * 10;
    leadFar = stepEnd + rate * -7;
    stepEnd += rate * 5;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadNear, 40, mario, luigi, target);
        PRESS_WINDOW(mario, leadFar, stepEnd, mario, A_BUTTON, -0x14, 0x14, 1, -0x2A, 0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, -0x2A, 0x14, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);

    if (timerMode != TIMING_PENDING && step_in_window(mario, stepFull, stepEnd))
    {
        if (timerMode > TIMING_MISSED)
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            SET_HIT_STATUS(mario, 0, 0x100);
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            SET_HIT_STATUS(mario, 0, 0x100);
        }
        linkResult = resolve_contact_action(mario, target, 0, 0, hit);
        mario->count++;
        if (!(hit & HIT_PIERCES) && linkResult == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (timerMode > TIMING_MISSED)
            effect_spawn_at(0x2E29, POS_PX(mario), target);
        else
            effect_spawn_at(0x6F7, POS_PX(mario), target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (step_reached(mario, PATH_END))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(mario, 4, 0x2030);
    }

    if (mario->flags.motion.done)
        self->state = splash_bros_solo_return;
}

void splash_bros_solo_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(luigi, 0x300);
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, HOME_PX(mario->part), -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x28;
            set_motion_offsets(mario, 0x7CC);
        }
        if (ACTOR_ACTIVE(mario))
        {
            mario->state = NULL;
            start_action_4(mario);
        }
    }
}

/* Meanwhile Luigi walks towards the target; he stops half way (splash_bros_luigi_stop). */
void splash_bros_luigi_walk(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (ACTOR_ACTIVE(luigi))
    {
        // Partner's target, 8.8 fixed point rounded toward 0, plus its offset.
        place_targets(luigi, AIM_X(target), AIM_Y(target), 0, -1);
        set_motion_start(luigi, 0x200);
    }
    HERO_REST(luigi);
    self->state = splash_bros_luigi_stop;
}
