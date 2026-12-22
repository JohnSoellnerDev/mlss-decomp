/* Hero pair meeting: the pair pose start, each hero's go-to-partner and step states, and the
 * pair's meet and release. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_pair_meet.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "system/ram_routines.h"
#include "script/slot_values.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Starts a bros move with hero_a_go_to_partner. */
u32 hero_pair_start(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_a_go_to_partner);
    return 1;
}

// Pair-pose state: sets the pose's speed and sprite frame (STATUS_HEAVY: slow, STATUS_LIGHT: fast),
// plays sound 0x3F, and when hero A is in mode 2 or 4 sends it to 0x20 px left of the partner's
// target (plus the partner's x/y offsets, speed 0x300) and starts its run animation, facing along
// its span. Next state: hero_a_begin_step.
void hero_a_go_to_partner(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 x;
    s32 y;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = 0xCC;
        self->sprite->animSpeed = 0xC;
    }
    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = 0x199;
        self->sprite->animSpeed = 0x19;
    }
    play_sound(0x3F, -1);
    if (ACTOR_ACTIVE(mario))
    {
        x = target->baseX / 0x100 + target->ofsX - 0x20;
        y = target->baseY / 0x100 + target->ofsY;
        place_targets(mario, x, y, 0, -1);
        set_motion_start(mario, 0x300);
    }
    if (ACTOR_ACTIVE(mario))
    {
        HERO_REST_POSE(mario);
    }
    self->state = hero_a_begin_step;
}

/* Step of hero A's begin state: advances its body. Once the body's flag 0x20 is set, a walking
 * or jumping mode (2 or 4) starts a progress over 8 frames (0x4000 / 8 per frame), the hero's
 * active bit is cleared, and the body moves on to hero_a_show_anim_0. */
void hero_a_begin_step(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    step_motion(&marioPart->body);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(&marioPart->body, 8);
        }
        self->state = hero_a_show_anim_0;
    }
}

void hero_a_begin_step_sprite(struct Actor *self)
{
    /* Once the sprite's animation is over, starts the slow step. If the marioPart is active on the field, first
     * sets its rate to 0x4000 / 4, resets its progress, and clears the active flag. */
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    if (marioPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(&marioPart->body, 4);
        }
        self->state = hero_a_begin_slow_step;
    }
}

/* State of hero A's sequence: advances the progress of hero A's body; once it is done, sets
 * flag 0x40000000 on both heroes, plays sound 0x7C and, while the body is active, starts sprite
 * action 0x2024 and a new progress over 20 frames (0x4000 / 20 per frame). Clears the top 4 bits
 * of its timer and moves on to hero_a_step_with_input. */
void hero_a_begin_slow_step(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        set_cur_flags_both(0x40000000);
        play_sound(0x7C, -1); /* plays sound 0x7C */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 1, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 20);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_step_with_input;
    }
}

// Hero A's step while the player walks it along its route. Each frame the progress is advanced
// and the timer's top nibble is set to a pending action: a press of the button inside the step
// window starts a turn, reaching the end of the step sets the step-done bit, and holding the
// button down starts the next step. A pending action other than the first one switches the
// body to hero_a_step_once; otherwise the sprite is set up and the body hands over to the partner.
void hero_a_step_with_input(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    s32 stepEnd;
    s32 stepStart;
    s32 timerMode;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    stepEnd = PATH_END;
    stepStart = 0;
    state_stack_advance_progress(mario);
    if (marioPart->body.progress < stepEnd)
        marioPart->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&marioPart->body) == TIMING_PENDING)
    {
        if (step_in_window(&marioPart->body, stepStart, stepEnd) && (gSys.keys[1].pressed & 1))
            SET_TIMING_RESULT(mario, TIMING_HIT);
        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (step_reached(mario, stepEnd))
            {
                press_mark_a_done();
                SET_TIMING_RESULT(mario, TIMING_MISSED);
            }
            else
            {
                if (mario->progress <= stepEnd && ((gSys.keys[1].pressed & 1) || (gSys.keys[1].pressed & 3)))
                {
                    press_mark_a_done();
                    if (!press_b_open())
                    {
                        SET_TIMING_RESULT(mario, TIMING_MISSED);
                    }
                }
            }
        }
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_step_once);
        return;
    }
    if (!mario->flags.motion.done)
        return;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 3, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario))
    {
        START_PATH(mario, 8);
    }
    self->state = hero_a_link_to_partner;
}

/* Advances hero A's state-stack progress. Once hero A's body has flag 0x20 set (its link to this body is
 * made), clears slot 0x7E, resets its cc low bits and scale (0x100 = 1.0), resolves the hit on
 * the partner, counts it, and moves this body on to hero_a_begin_step_sprite_15. */
void hero_a_link_to_partner(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x7E, -1);
        marioPart->body.statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_SOLO | HIT_STEP(0) | HIT_AS_HAMMER | HIT_PIERCES |
                                   HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        mario->count++;
        self->state = hero_a_begin_step_sprite_15;
    }
}

/* Once hero A's sprite reports done, a hero in a mode-2 or mode-4 step gets a 15-frame step rate with
 * progress reset and its active flag cleared; then the body moves to hero_a_prepare_step. */
void hero_a_begin_step_sprite_15(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];

    if (marioPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(&marioPart->body, 0xF);
        }
        self->state = hero_a_prepare_step;
    }
}

/*
 * Hero pair state: steps hero A's progress and, once it has finished, puts an active hero A back to
 * its default action (unmirrored, sprite mode 0), restarts its progress to run out in 2 frames
 * (rate 0x4000 / 2) and goes on with hero_pair_place_finish.
 */
void hero_a_prepare_step(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 2);
        }
        self->state = hero_pair_place_finish;
    }
}

/*
 * Hero pair state: steps hero A's motion and, once it has finished, for hero A and then hero B (each only in
 * mode 2 or 4), sends the hero to its data's target position (8.8 fixed point, speed 0x400), sets the
 * standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces it along its span,
 * clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_finish(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        /* hero A */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);

        /* hero B */
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/*
 * Hero pair state: an active hero A starts action 2 (0x2024, sprite mode 1) and restarts its
 * progress to run out in a single frame (rate 0x4000 / 1); then hero_a_link_to_partner_b waits
 * for it.
 */
void hero_a_step_once(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (ACTOR_ACTIVE(&marioPart->body))
    {
        sprite_set_action(mario, 2, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario))
    {
        START_PATH(mario, 1);
    }
    self->state = hero_a_link_to_partner_b;
}

/* Link state for hero A: advances hero A's progress; once it has its link flag (0x20) set, drops
 * the slot-0x7D value, clears the cc bits, resets its scale to 1.0 and plays the link action
 * against the partner, then hands the partner's body on to hero_a_step_sprite_18. */
void hero_a_link_to_partner_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x7D, -1);
        marioPart->body.statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_SOLO | HIT_STEP(1) | HIT_AS_HAMMER | HIT_PIERCES |
                                   HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        mario->count++;
        self->state = hero_a_step_sprite_18;
    }
}

/*
 * Hero pair state: once hero A's animation has finished, an active hero A plays action 4
 * (0x2024) with sprite mode 0 and restarts its progress to run out in 18 frames
 * (rate 0x4000 / 0x12), then goes on with hero_a_show_anim_5.
 */
void hero_a_step_sprite_18(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 4, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0x12);
        }
        self->state = hero_a_show_anim_5;
    }
}

/* Waits for hero A's current animation to finish, then puts it in its default pose (action 0,
 * unmirrored), lets its progress run for 2 frames and moves on to
 * pair_meet_hero_pair_place_finish_b. */
void hero_a_sprite_step_2(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            /* progress counts up to 0x4000 at rate per frame */
            START_PATH(mario, 2);
        }
        self->state = pair_meet_hero_pair_place_finish_b;
    }
}

/* Advances hero A's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void pair_meet_hero_pair_place_finish_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/* Advances hero A's progress. Once it is done and hero A is in an active mode, hero A plays action 5 with
 * animation 0x2024 and sprite mode 1. Then this body moves on to hero_a_sprite_step_2. */
void hero_a_show_anim_5(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 5, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_sprite_step_2;
    }
}

/* Advances hero A's progress. Once that is done, an active hero A (mode 2 or 4) shows animation 0x2024 held
 * on its last frame, and this body moves on to hero_a_begin_step_sprite. */
void hero_a_show_anim_0(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_begin_step_sprite;
    }
}

/* Starts a bros move with hero_b_go_to_partner. */
u32 pair_meet_hero_pair_start_b(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_b_go_to_partner);
    return 1;
}

/* Pair-pose state: sets the pose's speed (body->frame) and sprite frame (STATUS_HEAVY: slow,
 * STATUS_LIGHT: fast), plays sound 0x3F, and when hero B is in mode 2 or 4 sends it to 0x28 px left of
 * the partner's target (plus the partner's x/y offsets, speed 0x300) and starts its run animation,
 * facing along the span. Next state: hero_b_begin_step. */
void hero_b_go_to_partner(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;
    s32 x;

    if ((self->part->status & STATUS_HEAVY) != 0)
    {
        self->motionSpeed = 0xCC;
        self->sprite->animSpeed = 0xC;
    }
    if ((self->part->status & STATUS_LIGHT) != 0)
    {
        self->motionSpeed = 0x199;
        self->sprite->animSpeed = 0x19;
    }
    play_sound(0x3F, -1);
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        x = target->baseX / 0x100 + target->ofsX - 0x28;
        place_targets(luigi, x, target->baseY / 0x100 + target->ofsY, 0, -1);
        set_motion_start(luigi, 0x300);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        HERO_REST_POSE(luigi);
    }
    self->state = hero_b_begin_step;
}

/* Steps hero B's motion. Once its flag 0x20 is set, a hero in mode 2 or 4 gets its walk rate (0x4000 / 11)
 * and progress reset and the flag cleared; then it waits in hero_b_show_anim_0. */
void hero_b_begin_step(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    step_motion(&luigiPart->body);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 0xB);
        }
        self->state = hero_b_show_anim_0;
    }
}

/* Once hero B's sprite animation is over, starts the slow step. If the hero is active on the field, first
 * sets its rate to 0x4000 / 4, resets its progress, and clears the active flag. */
void hero_b_begin_step_sprite(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (luigiPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 4);
        }
        self->state = hero_b_begin_slow_step;
    }
}

/* Advances hero B's progress; once it's done, calls set_cur_flags_both(0x40000000), plays sound 0x7C,
 * puts B in action 1 (0x2053), starts a slow step (rate 0x4000 / 20), keeps the low 12 bits of B's
 * timer and goes on in hero_b_step_with_input. */
void hero_b_begin_slow_step(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        set_cur_flags_both(0x40000000);
        play_sound(0x7C, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 1, 0x2053, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 20);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_with_input;
    }
}

/* Hero B's step while it waits for the player: its progress advances, and inside the step window
   the keys set the top nibble of the body's timer (a pending command, low 12 bits kept). A pending
   command with a high enough value steps the hero (hero_b_step_once); otherwise, once the step
   ends, the hero links to its partner (hero_b_link_to_partner). */
void hero_b_step_with_input(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    s32 stepEnd;
    s32 stepStart;
    s32 tmode;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    stepEnd = PATH_END;
    stepStart = 0;
    state_stack_advance_progress(luigi);
    if (luigiPart->body.progress < stepEnd)
        luigiPart->body.flags.bits.absTarget = 0;
    if (TIMING_RESULT(&luigiPart->body) == TIMING_PENDING)
    {
        if (step_in_window(&luigiPart->body, stepStart, stepEnd) && (gSys.keys[1].pressed & 2))
            SET_TIMING_RESULT(luigi, TIMING_HIT);
        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, stepEnd))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
            }
            else if (luigi->progress <= stepEnd && (gSys.keys[1].pressed & 3) != 0)
            {
                press_mark_b_done();
                if (!press_a_open())
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                }
            }
        }
    }
    tmode = TIMING_RESULT(luigi);
    if (tmode != TIMING_PENDING && step_in_window(luigi, stepStart, stepEnd) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_step_once);
        return;
    }
    if (!luigi->flags.motion.done)
        return;
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 3, 0x2053, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 8);
    }
    self->state = hero_b_link_to_partner;
}

/*
 * State step for hero B: advances hero B's progress, and once its flag 0x20 is set, clears slot 0x7E,
 * clears its cc bits and puts its scale back to 0x100 (1.0), resolves the hit on
 * the partner, counts it, and moves on to hero_b_begin_step_sprite_15.
 */
void hero_b_link_to_partner(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x7E, -1);
        luigiPart->body.statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_SOLO | HIT_STEP(0) | HIT_AS_HAMMER | HIT_PIERCES |
                                   HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        luigi->count++;
        self->state = hero_b_begin_step_sprite_15;
    }
}

/* Hero B's sprite has flag 8 set: if he is in mode 2 or 4, his step starts at rate 0x4000 / 15 from progress 0,
   and his active bit is cleared. Either way the state moves on to hero_b_prepare_step. */
void hero_b_begin_step_sprite_15(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (luigiPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 0xF);
        }
        self->state = hero_b_prepare_step;
    }
}

/* Advances hero B's state-stack progress. When its motion ends, hero B (if it is in mode 2 or 4)
   takes action 0 unflipped, starts a new progress over 2 frames (rate 0x4000 / 2), and the state
   goes on with hero_pair_place_a_then_b. */
void hero_b_prepare_step(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, -1, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 2);
        }
        self->state = hero_pair_place_a_then_b;
    }
}

/* Advances hero B's state-stack progress. When its motion ends, each hero in turn (A, then B)
   walks back to its home spot (its data's target, in 1/256 pixels), takes its idle action facing
   along its span, and clears its state to enter the finish rebuild. */
void hero_pair_place_a_then_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/* Hero B (if it is in mode 2 or 4) takes action 2 (0x2053) with sprite mode 1 and starts a new
   progress over a single frame (rate 0x4000 / 1); the state goes on with hero_b_link_to_partner_b. */
void hero_b_step_once(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        sprite_set_action(luigi, 2, 0x2053, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 1);
    }
    self->state = hero_b_link_to_partner_b;
}

/* Waits for the hero B body's motion to finish, then clears its link flag, resets its scale,
   runs the partner's release action and moves the body on to hero_b_sprite_step_20. */
void hero_b_link_to_partner_b(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x7D, -1);
        luigiPart->body.statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_SOLO | HIT_STEP(1) | HIT_AS_HAMMER | HIT_PIERCES |
                                   HIT_AVOIDED_WAITS | HIT_POPUP_ON_GROUND);
        luigi->count++;
        self->state = hero_b_sprite_step_20;
    }
}

/* Waits for hero B's sprite to finish its animation. Then hero B (if it is in mode 2 or 4) takes
 * action 4 (0x2053) without the sprite mode, starts a new progress over 20 frames (rate 0x4000 / 20),
 * and the state goes on with hero_b_show_anim_5. */
void hero_b_sprite_step_20(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 4, 0x2053, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 20);
        }
        self->state = hero_b_show_anim_5;
    }
}

/* Hero B state (after hero_b_show_anim_5): once its animation has finished, switches it back to action 0,
 * unmirrored, in sprite mode 0, starts a 2-frame progress step and hands over to hero_pair_place_b_then_a. */
void hero_b_sprite_step_2(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0xFFFFFFFF, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 2);
        }
        self->state = hero_pair_place_b_then_a;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished, for hero B and then hero A (each only in
 * mode 2 or 4), sends the hero to its data's target position (8.8 fixed point, speed 0x400), sets the
 * standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces it along its span,
 * clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_b_then_a(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        /* hero B */
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_REST_POSE(luigi);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }

        /* hero A */
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (MODE_IS_ACTIVE(mario->mode.byte))
        {
            HERO_REST_POSE(mario);
        }
        if (MODE_IS_ACTIVE(mario->mode.byte))
        {
            HERO_END_ACTION(mario);
        }
    }
}

/* Advances hero B's motion. Once it is active, a hero in mode 2 or 4 switches to the show animation (action
 * 5, art 0x2053) with its sprite in mode 1, then the body moves on to hero_b_sprite_step_2. */
void hero_b_show_anim_5(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 5, 0x2053, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_sprite_step_2;
    }
}

/* Advances hero B's state stack. Once its motion has finished, if its mode is 2 or 4 (held or stopped) it
 * shows animation 0x2053 from action 0 and sets the sprite mode to 1, then moves on to
 * hero_b_begin_step_sprite. */
void hero_b_show_anim_0(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2053, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_begin_step_sprite;
    }
}
