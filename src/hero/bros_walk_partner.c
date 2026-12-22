/* Splash Bros., second part: both heroes drop on the target together, and the advanced form, in which Mario
 * bounces off Luigi a second time. The start of Swing Bros. (gMarioBrosAttacks[1]) follows; the rest of it is
 * in pair_regroup.c. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/actor_part.h"
#include "actor/actor_candidates.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_walk_partner.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "script/slot_values.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "hero/bros_timing.h"
#include "hero/pair_to_partner.h"
#include "hero/hero_inline.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Luigi hangs 30 px below Mario. */
void splash_bros_pair_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ - (0x1E << 8);
    if (mario->flags.motion.done)
    {
        play_sound(0x8E, -1);
        luigi->posX = mario->posX;
        luigi->posY = mario->posY;
        luigi->posZ = mario->posZ;
        HERO_PLAY_ONCE(mario, 5, 0x2030);
        HERO_PLAY_ONCE(luigi, 3, 0x205F);
        effect_spawn_at(0x2F90, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100 + 0x17, mario);
        self->state = splash_bros_pair_dive_start;
    }
}

void splash_bros_pair_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_PX(target), -1);
            set_motion_speed_aux(mario, 0, 0xC0);
        }
        HERO_PLAY_ONCE(mario, 6, 0x2030);
        HERO_PLAY_ONCE(luigi, 4, 0x205F);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_bros_pair_dive;
    }
}

void splash_bros_pair_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 fullProgress;
    s32 rate;
    s32 leadStep5;
    s32 leadStep7;
    s32 timerMode;
    u32 hit;
    s32 linkResult;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    fullProgress = PATH_END;
    leadStep5 = 0x4000;
    step_motion_scaled(mario);
    gWorld->brosFlags.bits.bothReturn = 1;
    rate = mario->motionStart;
    leadStep7 = leadStep5 + rate * -7;
    leadStep5 += rate * -5;
    end = fullProgress + rate * 7;

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadStep7, 50, mario, luigi, target);
        PRESS_WINDOW(mario, leadStep5, end, mario, A_BUTTON, -0x14, 0x14, 2, -0x2A, 0x14, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, end, mario, A_BUTTON, -0x2A, 0x14, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);

    if (timerMode != TIMING_PENDING && step_in_window(mario, fullProgress, end))
    {
        if (timerMode > TIMING_MISSED)
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            SET_HIT_STATUS(mario, 0, 0x100);
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_JUMP | HIT_REACHES |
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
            effect_spawn_at(0x2E47, POS_PX(mario), target);
        else
            effect_spawn_at(0x70B, POS_PX(mario), target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    gWorld->brosFlags.bits.bothReturn = 0;

    if (step_reached(mario, leadStep5))
        set_cur_flags_both(0x40000000);

    if (step_reached(mario, PATH_END))
    {
        play_sound(0x55, -1);
        HERO_PLAY_LOOP(mario, 7, 0x2030);
        HERO_PLAY_LOOP(luigi, 5, 0x205F);
    }

    if (mario->flags.motion.done)
        self->state = splash_bros_pair_return;
}

void splash_bros_pair_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            // Home position, 8.8 fixed point rounded toward 0.
            place_targets(luigi, HOME_PX(luigi->part), -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x28;
            set_motion_offsets(luigi, 0x7CC);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->state = NULL;
            start_action_4(luigi);
        }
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

void splash_bros_luigi_leap(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            // A's target, 8.8 fixed point rounded toward 0, plus A's offsets.
            place_targets(luigi, AIM_X(mario), AIM_Y(mario), mario->baseZ / 0x100 - 0x1E, -1);
            luigi->arcHeight = mario->baseZ / 0x100 + 0x14;
            set_motion_offsets(luigi, 0x800);
        }
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        self->state = splash_bros_luigi_catch;
    }
}

void splash_bros_luigi_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *spriteA;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2F7D, POS_PX(mario), mario);
        play_sound(0x54, -1);
        HERO_START_PATH(luigi, 20);
        spriteA = mario->sprite;
        sprite_set_action(luigi, 2, 0x205F, spriteA->frame);
        // A's art (spriteId) with the low nibble of vy plus one in bits 12-15.
        sprite_set_action(mario, spriteA->anim, SPRITE_ID(spriteA), spriteA->frame);
        self->state = splash_bros_pair_hang;
    }
}

/* Mario flies on until he is over Luigi, faster when Luigi is behind him. */
void splash_adv_turn_back(struct Actor *self)
{
    struct Actor *mario;

    struct Actor *luigi;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->baseX < mario->baseX)
    {
        u16 *progress = &mario->progress;

        *progress -= (mario->motionStart * mario->motionSpeed) / 0x80;
    }
    step_motion(mario);
    // A's position and its target are no longer on the same side of B's target X.
    if ((mario->posX - luigi->baseX) * (mario->baseX - luigi->baseX) <= 0)
    {
        mario->posX = luigi->baseX;
        mario->posY = luigi->baseY;
        HERO_PLAY_ONCE(mario, 8, 0x2030);
        HERO_START_PATH(mario, 8);
        self->state = splash_adv_drop_start;
    }
}

void splash_adv_drop_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            // B's target, 8.8 fixed point rounded toward 0, plus B's offsets.
            place_targets(mario, AIM_PX(luigi) - 8, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x300);
        }
        HERO_PLAY_ONCE(luigi, 6, 0x205F);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_adv_land_on_luigi;
    }
}

/* Luigi has to throw Mario back up with B. */
void splash_adv_land_on_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 zLimit;
    s32 rate;
    s32 leadStep;
    s32 nearMark;
    s32 stepNear;
    s32 stepEnd;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(mario);

    zLimit = luigi->ofsZ - 0xC;
    if (mario->posZ / 0x100 < zLimit)
    {
        if (luigi->sprite->scaleY == 0x100)
            play_sound(0x7C, -1);
        luigi->sprite->scaleY = DIV(mario->posZ, zLimit);
    }

    rate = mario->motionStart;
    leadStep = -(rate << 3) + 0x4000;
    nearMark = PATH_END - rate * 6;
    stepNear = nearMark;
    stepEnd = rate * 4 + PATH_END;
    if (mario->progress < stepEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadStep, 20, mario, luigi, target);
        PRESS_WINDOW(mario, stepNear, stepEnd, luigi, B_BUTTON, 0x18, 0, 1, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, nearMark, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, splash_adv_launch);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x30, -1);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, AIM_X(target) - 8, AIM_Y(target), AIM_Z(target) - 8, -1);
        JUMP_ON_TOP(mario, target, 0x1000, 0x40, 0x600);
    }
    HERO_PLAY_LOOP(mario, 0xC, SPRITE_MARIO);
    HERO_PLAY_ONCE(luigi, 7, 0x205F);
    self->state = splash_adv_low_hit;
}

void splash_adv_low_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    step_motion(mario);
    if (luigi->sprite->scaleY <= 0xFF)
    {
        luigi->sprite->scaleY += 0x10;
        if (luigi->sprite->scaleY > 0x100)
            luigi->sprite->scaleY = 0x100;
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HERO_PLAY_ONCE(mario, 0xC, 0x2030);
        HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);
        SET_HIT_STATUS(mario, 0, 0x100);
        result = resolve_contact_action(mario, target, 0, 0,
                                        HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_AS_JUMP |
                                            HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;
        if (result == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 x;
            s32 y;
            s32 z;

            x = AIM_X(target);
            y = AIM_Y(target);
            z = AIM_Z(target);
            effect_spawn_at(0x70B, x, y, z, target);
        }
        HERO_START_PATH(mario, 8);
        self->state = splash_adv_low_bounce;
    }
}

void splash_adv_low_bounce(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x30, -1);
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_X(mario) - 0x3C, AIM_Y(mario), 0, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x28;
            set_motion_offsets(mario, 0x500);
        }
        HERO_PLAY_LOOP(mario, 0xB, SPRITE_MARIO);
        self->state = splash_adv_low_land;
    }
}

void splash_adv_low_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 8, 0x2034);
        mario->sprite->oam.bits.flipX = 1;
        self->state = splash_adv_low_return;
    }
}

void splash_adv_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void splash_adv_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(0x62, -1);
    effect_spawn_at(0x2F9E, POS_PX(mario), mario);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, AIM_PX(target) + 0x3C, -1);
        // The target's top: its own z offset if it is its object's main self, else its frame's.
        JUMP_ON_TOP(mario, target, 0x1000, 0x40, 0x600);
    }
    HERO_PLAY_LOOP(mario, 9, 0x2030);
    HERO_PLAY_ONCE(luigi, 7, 0x205F);
    self->state = splash_adv_rise;
}

void splash_adv_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario);
    if (luigi->sprite->scaleY <= 0xFF)
    {
        luigi->sprite->scaleY += 0x10;
        if (luigi->sprite->scaleY > 0x100)
            luigi->sprite->scaleY = 0x100;
    }
    if (mario->flags.motion.done)
    {
        HERO_PLAY_LOOP(mario, 3, 0x2030);
        HERO_START_PATH(mario, 0xC);
        self->state = splash_adv_dive_start;
    }
}

void splash_adv_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_PX(target) - 4, -1);
            set_motion_speed_aux(mario, 0, 0xCC); /* start speed 0, acceleration 0xCC */
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = splash_adv_dive;
    }
}

/* Reset the contact bits and scale, then start the contact action on the partner. */
static inline s32 link_partner(struct Actor *a, struct Actor *partner, u32 hit)
{
    SET_HIT_STATUS(a, 0, 0x100);
    return resolve_contact_action(a, partner, 0, 0, hit);
}

void splash_adv_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead6;
    s32 lead4;
    u32 hit;
    s32 linked;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepStart = PATH_END;
    step_motion_scaled(mario);
    rate = mario->motionStart;
    lead6 = stepEnd - rate * 6;
    lead4 = stepEnd - (rate << 2);
    stepEnd += rate << 1;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead6, 20, mario, luigi, target);
        PRESS_WINDOW(mario, lead4, stepEnd, mario, A_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);

    if (tmode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd))
    {
        if (tmode > TIMING_MISSED)
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(8) | HIT_AS_JUMP | HIT_PIERCES |
                  HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            linked = link_partner(mario, target, hit);
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(7) | HIT_AS_JUMP | HIT_PIERCES |
                  HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            linked = link_partner(mario, target, hit);
        }
        mario->count++;
        if (!(hit & HIT_PIERCES) && linked == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (tmode > TIMING_MISSED)
            effect_spawn_at(0x2E47, POS_PX(mario), target);
        else
            effect_spawn_at(0x70B, POS_PX(mario), target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (mario->flags.bits.absTarget == 0)
        return;
    effect_spawn_at(0x2FF9, POS_PX(mario), mario);
    HERO_PLAY_LOOP(mario, 0xB, 0x2030);
    HERO_PLAY_LOOP(luigi, HERO_STAND, SPRITE_LUIGI);
    self->state = splash_adv_bounce_off;
}

void splash_adv_bounce_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, AIM_X(mario) - 60, AIM_Y(mario), 0, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 40; /* the arc's peak */
            set_motion_offsets(mario, 0x500);
        }
        HERO_PLAY_LOOP(mario, 0xA, 0x2030);
        self->state = splash_adv_tumble;
    }
}

void splash_adv_tumble(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    step_motion(mario);
    /* a third of 0x4000 */
    if (step_reached(mario, 0x1555) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 9, 0x2030);
    }
    /* two thirds */
    if (step_reached(mario, 0x2AAA) && ACTOR_ACTIVE(mario))
    {
        ACTOR_PLAY_LOOP(mario, 3, 0x2030);
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        HERO_PLAY_ONCE(mario, 8, 0x2034);
        self->state = splash_adv_return;
    }
}

void splash_adv_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);

        /* hero B */
        HERO_RETURN_HOME(luigi, 0x400);

        /* hero A */
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void splash_bros_pair_hang(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
            mario->state = splash_bros_pair_rise;
        luigi->state = NULL;
    }
}

void splash_bros_luigi_join(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
        luigi->state = splash_bros_luigi_wind_up;
    self->state = splash_bros_idle;
}

void splash_bros_luigi_stop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    if (luigi->progress > 0x1FFF)
    {
        play_sound(0x53, -1);
        HERO_PLAY_LOOP(luigi, 1, 0x205F);
        luigi->sprite->flags.bits.hold = 1;
        luigi->state = NULL;
    }
}

void splash_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        HERO_STAND(mario);
        self->state = splash_bros_wait_luigi;
    }
}

void splash_bros_luigi_wind_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_ACT_ONCE(luigi, HERO_WIND_UP);
    self->state = splash_bros_luigi_leap;
}

/* Luigi's states run the attack until he has reached Mario. */
void splash_bros_idle(struct Actor *self)
{
}

u32 swing_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, swing_bros_line_up);
    return 1;
}

void swing_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = 1;
    gWorld->mode.bits.advance =
        ((gParty->bros[0].hintJump >> 1) & 1) + (((u32)gParty->bros[0].advancedJump >> 1) & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    /* hero B: walk to the object, play the arrive action and rebuild */
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, obj_last_x(tracked_obj()) + 0x50, obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start(luigi, 0x200);
    }
    HERO_REST_AND_END(luigi);

    /* hero A: walk to the object and play the arrive action */
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, obj_last_x(tracked_obj()) + 0x28, obj_last_y(tracked_obj()) + 0x6E, 0, -1);
        set_motion_start(mario, 0x200);
    }
    HERO_REST(mario);
    self->state = hero_a_stop_anim;
}
