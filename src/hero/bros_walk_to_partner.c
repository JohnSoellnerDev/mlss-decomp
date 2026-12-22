/* The solo jumps of Mario and Luigi (gMarioSoloAttacks[0], gLuigiSoloAttacks[0]). The states run on the hero
 * whose turn it is; a press just before the landing makes the hit a good one. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_to_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "hero/timed_press.h"
#include "hero/world_mode.h"
#include "hero/body_steps.h"
#include "actor/actor_candidates.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* An orbiting body keeps its angle in targetX (8.8 fixed point, 256 = a full turn), its angular
   speed in targetY and its radius in targetZ. */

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
    effect_spawn_at(1, POS_PX(mario), mario);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, mario->part->homeX / 0x100 + 0x18, mario->part->homeY / 0x100,
                      mario->part->homeZ / 0x100, -1);
        set_motion_start(mario, 0x300);
    }
    HERO_REST(mario);
    self->state = mario_jump_arrive;
}

void mario_jump_arrive(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    step_motion(mario);
    if (mario->flags.motion.done)
    {
        HERO_START_PATH(mario, 2);
        self->state = mario_jump_wind_up;
    }
}

void mario_jump_wind_up(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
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
    /* sprite flags bit 3: the animation has finished */
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_PX(target), -1);
            /* the target's own self uses its offset, a part its current frame */
            JUMP_ON_TOP(mario, target, 0x5A4, 0x26, 0x680);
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
    s32 lo;
    s32 end;
    s32 hi;
    s32 rate;
    s32 result;
    s32 tmode;
    s32 x;
    s32 dx;
    s32 dy;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    lo = 0x4000;
    end = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    lo -= rate * 8;
    hi = rate * 4 + end;
    if (mario->progress < hi)
        mario->flags.bits.absTarget = 0;
    PRESS_ALONE(mario, A_BUTTON, lo, hi);
    tmode = TIMING_RESULT(mario);

    if (tmode != 0 && step_in_window(mario, end, hi) && tmode > 1)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, mario_jump_good_hit);
        return;
    }
    x = lo;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (step_reached_at(mario, x))
        set_cur_flags_both(0x40000000);
    dx = mario->dhStep;
    dy = mario->ground;
    x = DIV(dy << 14, dx);
    if (step_reached_at(mario, x) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (step_reached(mario, PATH_END))
    {
        HERO_PLAY_ONCE(mario, 7, SPRITE_MARIO);
        if (target->baseZ > 0x800)
        {
            target->target = mario;
            if (ACTOR_ACTIVE(target))
                target->state = mario_jump_target_hit;
        }
    }
    if (!mario->flags.motion.done)
        return;
    play_sound(0x2A, -1);
    SET_HIT_STATUS(mario, 0, 0x100);
    result = resolve_contact_action(mario, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_STEP(0) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;
    if (result == 1)
        obj_slot_update(mario);
    else
        self->state = mario_jump_weak_pause;
}

void mario_jump_weak_pause(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = PATH_END;
            mario->progress = 0;
            mario->flags.bits.absTarget = 0;
        }
        self->state = mario_jump_weak_bounce;
    }
}

void mario_jump_weak_bounce(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_X(mario) - 0x2E, AIM_Y(mario), 0, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x10;
            set_motion_offsets(mario, 0x633);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = mario_jump_weak_land;
    }
}

void mario_jump_weak_land(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    step_motion(mario);
    if (arc_mark_reached(mario))
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        HERO_ACT_ONCE(mario, HERO_FALL);
    }
    /* flags bit 5: step_motion has reached the end of the motion */
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1); /* plays sound 0x2E */
        HERO_PLAY_ONCE(mario, 0, 0x2004);
        effect_spawn_at(0x33, POS_PX(mario), mario);
        self->state = mario_jump_weak_return;
    }
}

void mario_jump_weak_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x3CC);
        HERO_RETURN_HOME(luigi, 0x3CC);
    }
}

/* Actor.dh when a body starts its fall: -0x1B3 in 8.8 fixed point, eased back toward 0 each frame */
#define BODY_SPEED_Z_START 0xFE4D

void mario_jump_good_hit(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > 0x800)
    {
        target->target = self;
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(target))
        {
            target->state = mario_jump_target_hit;
        }
    }
    play_sound(0x63, -1);
    SET_HIT_STATUS(mario, 0, 0x100);
    result = resolve_contact_action(mario, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_STEP(1) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;
    if (result == 1)
    {
        obj_slot_update(mario);
    }
    else
    {
        self->state = mario_jump_good_pause;
    }
}

void mario_jump_good_pause(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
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
    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(mario))
        {
            /* the data's target, from 8.8 fixed point to pixels */
            place_targets(mario, HOME_PX(mario->part), -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x16;
            set_motion_offsets(mario, 0x833);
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
    step_motion(mario);
    if (arc_mark_reached(mario))
    {
        HERO_ACT_ONCE(mario, HERO_FALL);
        HERO_RETURN_HOME(luigi, 0x400);
    }
    if (mario->flags.motion.done)
    {
        HERO_ACT_ONCE(mario, HERO_LAND);
        effect_spawn_at(0x1E, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100, mario);
        self->state = mario_jump_good_end;
    }
}

void mario_jump_good_end(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        HERO_STAND(mario);
        self->state = NULL;
        self->drawGroup = 0;
    }
}

/* A target in the air sinks, ever slower, and an enemy it stands on with it; then it goes back to its place. */
void mario_jump_target_sink(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    self->dh += 0x26;
    if (self->dh < 0)
    {
        self->posZ += self->dh;
        if (target->baseZ == target->posZ)
        {
            target->posZ = target->baseZ + self->dh;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the self is on the field */
    if (ACTOR_ACTIVE(self))
    {
        /* the data's target, from 8.8 fixed point to pixels */
        HERO_WALK_HOME(self, 0x100);
    }
    self->state = mario_jump_target_return;
}

void mario_jump_target_return(struct Actor *self)
{
    step_motion(self);
    if (self->flags.motion.done)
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

u32 luigi_jump_start(struct Actor *self)
{
    START_HERO_ATTACK(self, luigi_jump_step_forward);
    return 1;
}

void luigi_jump_step_forward(struct Actor *self)
{
    struct Actor *luigi;
    struct ActorPart *data;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    SET_SPEED_BY_WEIGHT(self, 160, 40);
    effect_spawn_at(1, luigi->posX / 0x100, luigi->posY / 0x100, luigi->posZ / 0x100, luigi);
    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        place_targets(luigi, data->homeX / 0x100 + 0x23, data->homeY / 0x100, data->homeZ / 0x100, -1);
        set_motion_start(luigi, 0x200);
    }
    HERO_REST(luigi);
    self->state = luigi_jump_arrive;
}

void luigi_jump_arrive(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_START_PATH(luigi, 2);
        self->state = luigi_jump_wind_up;
    }
}

void luigi_jump_wind_up(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_ACT_ONCE(luigi, HERO_WIND_UP);
        self->state = luigi_jump_leap;
    }
}

void luigi_jump_leap(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    /* sprite flags bit 3: the animation has finished */
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, AIM_PX(target), -1);
            /* the target's own self uses its offset, a part its current frame */
            JUMP_ON_TOP(luigi, target, 0x6E4, 0x2A, 0x680);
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
    s32 lo;
    s32 mid;
    s32 hi;
    s32 rate;
    s32 result;
    s32 tmode;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    lo = 0x4000;
    mid = 0x4000;
    step_motion(luigi);
    rate = luigi->motionStart;
    lo -= rate * 8;
    hi = rate * 4 + mid;
    if (luigi->progress < hi)
        luigi->flags.bits.absTarget = 0;
    PRESS_ALONE(luigi, B_BUTTON, lo, hi);
    tmode = TIMING_RESULT(luigi);

    if (tmode != 0 && step_in_window(luigi, mid, hi) && tmode > 1)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, luigi_jump_good_hit);
        return;
    }
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (step_reached(luigi, lo))
        set_cur_flags_both(0x40000000);
    if (step_reached(luigi, PATH_END))
    {
        HERO_PLAY_ONCE(luigi, 7, SPRITE_LUIGI);
        if (target->baseZ > 0x800)
        {
            target->target = self;
            if (ACTOR_ACTIVE(target))
                target->state = luigi_jump_target_hit;
        }
    }
    if (!luigi->flags.motion.done)
        return;
    play_sound(0x2A, -1);
    SET_HIT_STATUS(luigi, 0, 0x100);
    result = resolve_contact_action(luigi, target, 0, 0,
                                    HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_STEP(0) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (result == 1)
        obj_slot_update(luigi);
    else
        self->state = luigi_jump_weak_pause;
}

void luigi_jump_weak_pause(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->motionStart = PATH_END;
            luigi->progress = 0;
            luigi->flags.bits.absTarget = 0;
        }
        self->state = luigi_jump_weak_bounce;
    }
}

void luigi_jump_weak_bounce(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(luigi))
        {
            /* targetX / 0x100, rounded towards 0 */
            place_targets(luigi, AIM_X(luigi) - 0x38, AIM_Y(luigi), 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x10;
            set_motion_offsets(luigi, 0x600);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = luigi_jump_weak_land;
    }
}

void luigi_jump_weak_land(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    step_motion(luigi);
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_PLAY_ONCE(luigi, 0, 0x2005);
        effect_spawn_at(0x33, POS_PX(luigi), luigi);
        self->state = luigi_jump_weak_return;
    }
}

void luigi_jump_weak_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        // Hero A: place at the target and start moving.
        HERO_GO_HOME(mario, 0x399);
        // Standing action, mirrored when span.a >= span.b.
        HERO_REST_AND_END(mario);

        // Hero B: the same.
        HERO_RETURN_HOME(luigi, 0x399);
    }
}

void luigi_jump_good_hit(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *target;
    s32 result;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > 0x800)
    {
        target->target = self;
        if (ACTOR_ACTIVE(target))
        {
            target->state = luigi_jump_target_hit;
        }
    }
    play_sound(0x63, -1);
    SET_HIT_STATUS(luigi, 0, 0x100);
    result = resolve_contact_action(luigi, target, 0, 0,
                                    HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_STEP(1) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (result == 1)
    {
        obj_slot_update(luigi);
    }
    else
    {
        self->state = luigi_jump_good_pause;
    }
}

void luigi_jump_good_pause(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 6);
        self->state = luigi_jump_good_bounce;
    }
}

void luigi_jump_good_bounce(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, HOME_PX(luigi->part), -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 26;
            set_motion_offsets(luigi, 0x880);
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
    step_motion(luigi);
    if (arc_mark_reached(luigi))
    {
        HERO_ACT_ONCE(luigi, HERO_FALL);
        HERO_RETURN_HOME(mario, 0x400);
    }
    if (luigi->flags.motion.done)
    {
        HERO_ACT_ONCE(luigi, HERO_LAND);
        effect_spawn_at(0x1E, luigi->posX / 0x100, luigi->posY / 0x100, luigi->posZ / 0x100, luigi);
        self->state = luigi_jump_good_end;
    }
}

void luigi_jump_good_end(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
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
    self->dh += 0x26;
    if (self->dh < 0)
    {
        self->posZ += self->dh;
        if (target->baseZ == target->posZ)
        {
            target->posZ = target->baseZ + self->dh;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the self is on the field */
    if (ACTOR_ACTIVE(self))
    {
        /* the data's target, from 8.8 fixed point to pixels */
        HERO_WALK_HOME(self, 0x100);
    }
    self->state = luigi_jump_target_return;
}

void luigi_jump_target_return(struct Actor *self)
{
    step_motion(self);
    if (self->flags.motion.done)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}

void luigi_jump_target_hit(struct Actor *self)
{
    self->dh = 0xFE4D;
    self->state = luigi_jump_target_sink;
}
