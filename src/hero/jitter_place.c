/* Hero A's jitter placement near the partner, with its jitter steps and the pair's pose setup. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/jitter_place.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "hero/pair_scan.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Once hero A is idle (state 0), give hero B its default rate and clear its
   active flag if B is on the field, then switch this body to hero B's
   active animation. */
void hero_b_set_rate_if_idle(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->state == 0)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->motionStart = DIV(PATH_END, 0x10);
            luigi->progress = 0;
            luigi->flags.bits.absTarget = 0;
        }
        self->state = hero_b_active_anim_pair;
    }
}

/* State step: advances hero B's progress; once that step is done it plays sound 0xAF, starts hero B's action
 * 1 (0x2063) and puts hero A (if active) back in action 0, unflipped, then goes on in hero_b_anim_a_and_rate. */
void hero_b_active_anim_pair(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 1, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_anim_a_and_rate;
    }
}

/* Once hero B's sprite sets flag bit 3 (its animation ended): B (if active) starts action 0xA
   (0x2063) and a new progress over 20 frames (0x4000 / 20 a frame), and this body goes on in
   hero_b_pair_step_1948. */
void hero_b_anim_a_and_rate(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xA, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 20);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_pair_step_1948;
    }
}

/* Hero B steps in the pair: frame and layer values when the step starts, a body part and pose on
   the B key inside the window, the reached step or the A/B keys end it; then the rate for the
   next state. */
void hero_b_pair_step_1948(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepStart = 0;
    state_stack_advance_progress(luigi);

    if (luigi->progress < stepEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, stepStart, 20, mario, luigi, target);
        PRESS_WINDOW(luigi, stepStart, stepEnd, luigi, B_BUTTON, 0, 0x14, 3, 0, -0x28, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);
    if (tmode != TIMING_PENDING && step_in_window(luigi, stepStart, stepEnd) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_set_step_rate_and_release);
        return;
    }

    if (!luigi->flags.motion.done)
        return;

    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 6, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 7);
    }
    self->state = hero_a_active_fx_anim_next;
}

/* Attack step: waits for hero B's timed progress to finish. Then plays sound 0x7E, starts hero A's
 * action 9 (art 0x2034) if it can still act, spawns effect 0 on hero A and moves on to
 * hero_b_slot_anim_rate_next. */
void hero_a_active_fx_anim_next(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct ActorPart *luigiPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    state_stack_advance_progress(&luigiPart->body);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x7E, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 9, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0, POS_PX(mario), mario);
        self->state = hero_b_slot_anim_rate_next;
    }
}

/* Attack step: once hero B's animation has ended, plays sound 0xAF and, if hero B can still act,
 * starts its action 7 (art 0x2063) and a 35-frame timed progress (rate 0x4000 / 35). Then
 * hero_a_follow_partner_target waits for that progress to finish. */
void hero_b_slot_anim_rate_next(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 7, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 35);
        }
        self->state = hero_a_follow_partner_target;
    }
}

/*
 * Waits for hero B's timed progress to finish. Then plays sound 0x7E and effect 0 on hero A,
 * and, if hero A can still act, sends it to 10 px left of the target (body->partner) and starts
 * its looping action 0xA. visible_place_hero_a_active_link_partner hits the target on arrival.
 */
void hero_a_follow_partner_target(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct ActorPart *luigiPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x7E, -1);
        effect_spawn_at(0, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, target->baseX / 0x100 + target->ofsX - 0xA,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            set_motion_start(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xA, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = visible_place_hero_a_active_link_partner;
    }
}

/* Attack step: once hero A has finished moving next to the target (body->partner), plays sound
   0x63 and hits the target (resolve_contact_action), counting the hit. Spawns effect 0x6E3 on the
   target if it is still standing, starts hero A's action 0xB and moves on to
   hero_a_visible_place_on_target. */
void visible_place_hero_a_active_link_partner(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *target;
    s32 x;
    s32 y;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    target = self->target;
    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x63, -1);
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_PIERCES |
                                   HIT_REACHES | HIT_POPUP_ON_GROUND);
        mario->count++;
        /* still has hp, or can't be defeated */
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            x = target->baseX / 0x100 + target->ofsX + 4;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6E3, x, y, 0x10, target);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xB, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_visible_place_on_target;
    }
}

/* Attack step after the hit: once hero A's action has ended, a hero A standing on the ground
   (targetZ 0) that can still act gets hero_pair_place_and_finish as its own state. A hero A in the
   air hops back to 58 px left of its target, 8 px above it, at speed 0x500 (if it can still act),
   and this body moves on to hero_a_wide_step_finish. */
void hero_a_visible_place_on_target(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (mario->baseZ == 0)
        {
            if (ACTOR_ACTIVE(&marioPart->body))
                mario->state = hero_pair_place_and_finish;
        }
        else
        {
            if (ACTOR_ACTIVE(&marioPart->body))
            {
                place_targets(mario, mario->baseX / 0x100 + mario->ofsX - 0x3A,
                              mario->baseY / 0x100 + mario->ofsY, 0, -1);
                mario->arcHeight = mario->baseZ / 0x100 + 8;
                set_motion_offsets(mario, 0x500);
            }
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = hero_a_wide_step_finish;
        }
    }
}

/* Steps hero A's motion. When it passes the point ground / dhStep of the way (0x4000 = all of it), hero A
 * starts action 6; when the motion has finished, action 8 and effect 0x33 at its position, and the state goes
 * on with hero_a_sprite_active_anim8_to_2520. */
void hero_a_wide_step_finish(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    step_motion(mario);
    if (arc_mark_reached(mario) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0x33, POS_PX(mario), mario);
        self->state = hero_a_sprite_active_anim8_to_2520;
    }
}

// State callback (body is unused): once hero A's sprite has flag 8 set, both heroes (A first, each
// only in body mode 2 or 4) are put at their data's target (8.8 fixed point), start moving at
// speed 0x400, take the standing action (SPRITE_MARIO_REST unposed, SPRITE_LUIGI_REST posed) facing along their span,
// and hand over to finish_rebuild_checked.
void hero_pair_place_and_finish(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        // Hero A: place at the target and start moving.
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        // Standing action, mirrored when span.a >= span.b.
        HERO_REST_AND_END(mario);

        // Hero B: the same.
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/* Hero B (if it is active on the field) takes action 2 (0x2063) with sprite mode 1 and starts a new
   progress over 2 frames (rate 0x4000 / 2); the state goes on with hero_b_active_set_a_step_rate. */
void hero_b_set_step_rate_and_release(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        sprite_set_action(luigi, 2, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 2);
    }
    self->state = hero_b_active_set_a_step_rate;
}

/* Steps hero B's progress; once it has finished, sets slot 0x7C (play_sound), restarts an
   active hero A's progress over 24 frames (rate 0x4000 / 0x18), keeps the low 12 bits of A's
   timer and goes on with hero_a_step_c2850. */
void hero_b_active_set_a_step_rate(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct ActorPart *luigiPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    state_stack_advance_progress(&luigiPart->body);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x7C, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(mario, 0x18);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_step_c2850;
    }
}

/* Hero A steps while the world mode bits 6-7 are set: sprite height from the progress, frame and
   layer values at the start of the step, a body part and pose on the A key, then the next state. */
void hero_a_step_c2850(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 zero;
    s32 full;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    zero = 0;
    full = PATH_END;
    state_stack_advance_progress(mario);
    mario->sprite->scaleY = 0x110 - mario->progress / 0x40;

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        if (mario->progress < end)
        {
            mario->flags.bits.absTarget = 0;
        }

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (gWorld->mode.bits.advance != ADVANCE_NONE && step_reached(mario, 0))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_20(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                sprite_objects_draw_obj_tiles(0x4C, 0xC);
            }

            if (step_in_window(mario, zero, full))
            {
                if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
                    set_body_part(mario, 1, 0x18, 0, 0);
                else if (gWorld->mode.bits.advance == ADVANCE_HINT)
                    set_body_part(mario, 0xFF000000, 0x18, 0, 0);
                if ((gSys.keys[1].pressed & 1) != 0)
                {
                    body_set_pose(7, mario, 0x16, 0);
                    obj_free_parts(mario);
                    press_mark_a_done();
                    if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                    {
                        body_speed_reset(mario, luigi, target);
                        display_flush();
                    }
                    SET_TIMING_RESULT(mario, TIMING_HIT);
                }
            }

            if (TIMING_RESULT(mario) == TIMING_PENDING)
            {
                if (step_reached(mario, end))
                {
                    press_mark_a_done();
                    SET_TIMING_RESULT(mario, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(mario);
                }
                else
                {
                    if (mario->progress <= end && ((gSys.keys[1].pressed & 1) || (gSys.keys[1].pressed & 3)))
                    {
                        press_mark_a_done();
                        if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                        {
                            SET_TIMING_RESULT(mario, TIMING_MISSED);
                            body_speed_reset(mario, luigi, target);
                            display_flush();
                            obj_free_parts(mario);
                            body_set_pose(6, mario, 0x16, 0);
                        }
                    }
                }
            }
        }
        tmode = TIMING_RESULT(mario);
        if (tmode != TIMING_PENDING && step_in_window(mario, zero, full) && tmode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, hero_pair_mode_and_ready_anims);
            return;
        }
    }
    if (!mario->flags.motion.done)
        return;
    mario->sprite->scaleY = 0x100;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 2, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xC, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_b_sprite_active_anim3_to_2f20;
}

/* Once hero B's animation has finished: sound 0xAF, an active hero B plays action 0xB (0x2063), and
   an active hero A gets a fresh step of 10 frames (rate 0x4000 / 10, progress 0). Hero A's step marks
   (timer bits 12-15) are cleared and hero_a_step_window_2fec runs the step. */
void hero_b_visible_anim_b_rate_a(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xB, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0xA);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_step_window_2fec;
    }
}

/* Hero A steps through the window: frame and layer values at the marks around the end of the
   step, a body part and pose for hero B on the B key, then the partner target, height and the
   next state. */
void hero_a_step_window_2fec(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepMid;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    s32 height;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepMid = PATH_END;
    state_stack_advance_progress(mario);
    rate = mario->motionStart;
    leadStep = stepEnd - rate * 10;
    stepLo = stepEnd - (rate << 3);
    stepEnd += rate << 1;

    if (mario->progress < stepEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadStep, 20, mario, luigi, target);
        PRESS_WINDOW(mario, stepLo, stepEnd, luigi, B_BUTTON, 0x14, 0, 1, 0, -0x28, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepMid, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_place_on_partner_offset);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7D, -1);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, target->baseX / 0x100 + target->ofsX - 10,
                      target->baseY / 0x100 + target->ofsY + 3, target->baseZ / 0x100 + target->ofsZ - 0x15,
                      -1);
        if (target == &target->part->body)
        {
            height = target->ofsZ;
        }
        else
        {
            find_frame_entry(target, 0);
            height = target->boxMaxZ;
        }
        height += target->baseZ / 0x100;
        height += DIV(0x19, height * height / 0x40 - 5);
        mario->arcHeight = height;
        set_motion_offsets(mario, 0x600);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 4, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_step_sprite_anim5_to_3754;
}

/* Moves hero A until its motion is done, then resolves its contact with the partner: plays sound
   slot 0x63, resets its scale, spawns effect 0x6E3 on the partner if it is showing (display
   timer or staysUp), and, if A is active, sends it to a spot just off its home position
   and plays its action 5 before handing over to hero_a_active_fx_anim_ready. */
void hero_a_active_link_place_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES |
                                   HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 x = target->baseX / 0x100 + target->ofsX + 4;
            s32 y = target->baseY / 0x100 + target->ofsY;

            effect_spawn_at(0x6E3, x, y, 0x10, target);
        }
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, mario->part->homeX / 0x100 + 9, mario->part->homeY / 0x100 + 0x10,
                          mario->part->homeZ / 0x100, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_active_fx_anim_ready;
    }
}

/* Moves hero A along the hop hero_a_active_link_place_finish started; when it lands, plays sound
   0x2E and spawns effect 0x1E where A stands, gives A (if active) action 8 of sprite 0x2034 and
   hands over to hero_pair_place_and_finish_alt. */
void hero_a_active_fx_anim_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 8, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_place_and_finish_alt;
    }
}

/* Once hero A's animation has finished, sends each active hero (A first, then B) back to its home
   spot, gives it its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_pair_place_and_finish_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Sets the top two bits of the world's mode byte and hero A's sprite field 0x06 to 0x100, plays
   action 3 of sprite 0x2034 on hero A and action 0xC of sprite 0x2063 on hero B (each in play mode 1,
   if that hero is active), then hands over to hero_b_sprite_active_anim3_to_3bec. */
void hero_pair_mode_and_ready_anims(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->sprite->scaleY = 0x100;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 3, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xC, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_b_sprite_active_anim3_to_3bec;
}

/* Once hero B's animation has finished: plays sound 0xAF, gives B (if active) action 0xB of sprite
   0x2063, restarts A's progress (if A is active) at a rate that runs it out in 10 frames, keeps the
   low 12 bits of A's timer and hands over to hero_a_walk_to_partner_3cb8. */
void hero_b_visible_anim_b_rate_a_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xB, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario))
        {
            /* 0x4000 is a whole run, spread over 10 frames */
            START_PATH(mario, 0xA);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_walk_to_partner_3cb8;
    }
}

/* Hero A walks to the partner: frame and layer values at the marks before the end of the step,
   a body part and pose for hero B on the B key, then the partner target and the next state. */
void hero_a_walk_to_partner_3cb8(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead10;
    s32 lead8;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepStart = PATH_END;
    state_stack_advance_progress(mario);
    rate = mario->motionStart;
    lead10 = stepEnd - rate * 10;
    lead8 = stepEnd - (rate << 3);
    stepEnd += rate << 1;

    if (mario->progress < stepEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead10, 20, mario, luigi, target);
        PRESS_WINDOW(mario, lead8, stepEnd, luigi, B_BUTTON, 0x18, 0, 1, 0, -0x28, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_jitter_place_near_partner);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7D, -1);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, target->baseX / 0x100 + target->ofsX - 10,
                      target->baseY / 0x100 + target->ofsY + 3, target->baseZ / 0x100 + target->ofsZ - 0x15,
                      -1);
        set_motion_start(mario, 0x600);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 5, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_a_active_link_place_finish_alt;
}

/* Hero A's jump has landed on the partner: resolve the hit (count it, spark effect 0x6F7 on the
   partner if it is still standing or busy), then, if hero A is still in play, send it jumping back to
   its home position (action 5) and go on to hero_a_active_fx_anim_ready_alt. */
void hero_a_active_link_place_finish_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES |
                                   HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 sparkX = target->baseX / 0x100 + target->ofsX + 6;
            s32 sparkY = target->baseY / 0x100 + target->ofsY;

            effect_spawn_at(0x6F7, sparkX, sparkY, 0x14, target);
        }
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, mario->part->homeX / 0x100 + 9, mario->part->homeY / 0x100 + 0x10,
                          mario->part->homeZ / 0x100, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_active_fx_anim_ready_alt;
    }
}

/* Hero A's jump back home: moves hero A until the motion is done, then plays the landing sound 0x2E and
 * effect 0x1E at its feet, takes landing action 8 (images 0x2034) in play mode 1 if it is still in play (mode
 * 2 or 4), and goes on to hero_pair_place_and_finish_alt2. */
void hero_a_active_fx_anim_ready_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 8, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_place_and_finish_alt2;
    }
}

// State callback (body is unused): once hero A's sprite has flag 8 set, both heroes (A first, each
// only in body mode 2 or 4) are put at their data's target (8.8 fixed point), start moving at
// speed 0x400, take the standing action (SPRITE_MARIO_REST unposed, SPRITE_LUIGI_REST posed) facing along their span,
// and hand over to finish_rebuild_checked.
void hero_pair_place_and_finish_alt2(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        // Hero A: place at the target and start moving.
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        // Standing action, mirrored when span.a >= span.b.
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }
        // Hero B: the same.
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* (x, y) jitter of hero A for the first repeats, indexed by the repeat count. */
extern s8 gJitterTable1[];
/* Box for the later repeats' random jitter: two corners (x0, y0, x1, y1). */
extern s8 gJitterRange1[];

/* Spawns effect 0x2FE6 at hero A and sends hero A jumping (speed 0x600, pose 0x2034) to just beside and
   below the partner's top; the jump's height is the partner's top height plus 0x90 / (h * h / 0x40 + 12).
   Clears hero A's flag bits above the repeat count, then goes on to hero_a_step_window_c491c. */
void hero_a_place_on_partner_offset(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 height;

    effect_spawn_at(0x2FE6, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100 + 8, mario);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, (target->baseX / 0x100) + target->ofsX - 10,
                      (target->baseY / 0x100) + target->ofsY + 3,
                      (target->baseZ / 0x100) + target->ofsZ - 0x15, -1);
        /* the target's own top: its offset when it is its data's main self, else its frame's */
        if (target == &target->part->body)
        {
            height = target->ofsZ;
        }
        else
        {
            find_frame_entry(target, 0);
            height = target->boxMaxZ;
        }
        height += target->baseZ / 0x100;
        height += DIV(0x90, (height * height) / 0x40 + 0xc);
        mario->arcHeight = height;
        set_motion_offsets(mario, 0x600);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 4, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_step_window_c491c;
}

/* Reset the contact bits and scale, then start the contact action on the partner. */
static inline s32 link_partner(struct Actor *a, struct Actor *partner, u32 hit)
{
    a->statusArg.bits.value = 0;
    a->statusExtra = 0x100;
    return resolve_contact_action(a, partner, 0, 0, hit);
}

/* Hero A steps through the timing window: frames and poses change at the window marks, the A key in the
 * window sets a pose, a window hit links the partner and spawns an effect, then, once the sprite's animation
 * has ended, moves the hero to its next state. */
void hero_a_step_window_c491c(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 lead6;
    u32 hit;
    s32 link;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    full = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    lead10 = end - rate * 10;
    lead6 = end - rate * 6;
    end += rate << 2;

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead10, 20, mario, luigi, target);
        PRESS_WINDOW(mario, lead6, end, mario, A_BUTTON, 0x18, 0, 2, 0x14, -0x14, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, end, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);

    if (tmode != TIMING_PENDING && step_in_window(mario, full, end))
    {
        if (tmode > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            link = link_partner(mario, target, hit);
        }
        else
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            link = link_partner(mario, target, hit);
        }
        mario->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (tmode > TIMING_MISSED)
            effect_spawn_at(0x2E7A, POS_PX(mario), target);
        else
            effect_spawn_at(0x6F7, mario->posX / 0x100 + 4, mario->posY / 0x100, mario->posZ / 0x100 + 0x14,
                            target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_step_pose_c5054;
    }
}

/* Hero A step with pose: the marks of the step set the window for hero A's pose on the A key, then
   at the end of the step it links the partner, sets hero A's pose and place targets, and hands
   over to hero_a_active_fx_anim_ready_b. */
void hero_a_step_pose_c5054(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead10;
    s32 lead6;
    u32 hit;
    s32 linked;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepStart = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    lead10 = stepEnd - rate * 10;
    lead6 = stepEnd - rate * 6;
    stepEnd += rate << 2;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead10, 20, mario, luigi, target);
        PRESS_WINDOW(mario, lead6, stepEnd, mario, A_BUTTON, 0x18, 0, 2, 0x14, -0x14, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);

    if (tmode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd))
    {
        if (tmode > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            linked = link_partner(mario, target, hit);
        }
        else
        {
            hit = HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_PIERCES | HIT_REACHES |
                  HIT_POPUP_ON_BODY;
            linked = link_partner(mario, target, hit);
        }
        mario->count++;
        if (!(hit & HIT_PIERCES) && linked == 1)
        {
            obj_slot_update(mario);
            return;
        }
        if (tmode > TIMING_MISSED)
            effect_spawn_at(0x2E7A, POS_PX(mario), target);
        else
            effect_spawn_at(0x6F7, mario->posX / 0x100 + 4, mario->posY / 0x100, mario->posZ / 0x100 + 0x14,
                            target);
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        mario->flags.bits.absTarget = 1;
    }

    if (step_reached(mario, PATH_END))
        play_sound(0x55, -1);

    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            struct ActorPart *data = mario->part;

            place_targets(mario, data->homeX / 0x100 + 9, data->homeY / 0x100 + 0x10, data->homeZ / 0x100,
                          -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x400);
        }
        self->state = hero_a_active_fx_anim_ready_b;
    }
}

/* Attack step: runs hero A's motion; once it has arrived, plays sound 0x2E, spawns effect 0x1E at
 * hero A, starts its action 7 (art 0x2034) if it can still act, and moves on to
 * hero_pair_place_and_finish_alt3. */
void hero_a_active_fx_anim_ready_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_place_and_finish_alt3;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, send both heroes (A first,
 * then B) walking back to the home positions stored in their HeroData at speed 0x400.
 * Each hero on the field gets the walk action (SPRITE_LUIGI_REST if it has a pose, else SPRITE_MARIO_REST),
 * faces the way it walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_and_finish_alt3(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/* Gives hero A its jitter for this repeat (from gJitterTable1 for the first four, random within
   gJitterRange1 after that), spawns effect 0x2FE6 at hero A, moves hero A to just beside and below
   the partner's top and gives it pose 0x2034, then goes on to hero_a_jitter_step_5ca4. */
void hero_a_jitter_place_near_partner(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;
    s32 repeat;
    s32 jitterX;
    s32 jitterY;

    repeat = TIMING_COUNT(mario);
    if (repeat <= 3)
    {
        marioPart->body.dy = gJitterTable1[repeat * 2];
        marioPart->body.dh = gJitterTable1[TIMING_COUNT(mario) * 2 + 1];
    }
    else
    {
        s8 *box = gJitterRange1;

        if (box[0] < box[2])
            jitterX = box[0] + rand_below(box[2] - box[0], mt19937_next());
        else
            jitterX = box[2] + rand_below(box[0] - box[2], mt19937_next());
        marioPart->body.dy = jitterX;

        if (box[1] < box[3])
            jitterY = box[1] + rand_below(box[3] - box[1], mt19937_next());
        else
            jitterY = box[3] + rand_below(box[1] - box[3], mt19937_next());
        mario->dh = jitterY;
    }
    effect_spawn_at(0x2FE6, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100 + 8, mario);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, (target->baseX / 0x100) + target->ofsX - 10,
                      (target->baseY / 0x100) + target->ofsY + 3,
                      (target->baseZ / 0x100) + target->ofsZ - 0x15, -1);
        set_motion_start(mario, 0x600);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 4, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_jitter_step_5ca4;
}

/* Hero A's jitter step: its progress advances, and inside the jittered window (stepLo..stepEnd) the
   keys set the top nibble of its timer, a pending command (low 12 bits kept). A pending command with a
   high enough value links it to its partner (hero_a_jitter_link_partner); otherwise the step ends and
   the hero switches to the timer pose state. */
void hero_a_jitter_step_5ca4(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepMid;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepMid = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    leadStep = stepEnd - rate * 10;
    stepLo = mario->dy * rate + stepEnd;
    stepEnd += mario->dh * rate;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadStep, 20, mario, luigi, target);
        PRESS_WINDOW(mario, stepLo, stepEnd, mario, 1, 0, 0x14, 2, 0x14, -0x14, mario, luigi, target);
        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            PRESS_MISSED(mario, stepEnd, mario, 1, 0x14, -0x14, mario, luigi, target);
        }
    }

    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepMid, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_jitter_link_partner);
        return;
    }

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_pair_timer_pose_6344;
    }
}

/* sprite_set_action ids for a hero standing still, without and with a pose. */
/* Most jitter hits hero A repeats (0: no limit), indexed by gWorld's difficulty bits. */
extern const u8 gPhaseTable[];
extern s8 gJitterTable2[];
extern s8 gJitterRange2[];

/* Hero A's pair step: moves hero A by its jitter, then on the A key inside the window sets pose and
   timer mode 2, the end mark sets timer mode 1, and once the timer runs out the jitter link is
   taken. Otherwise it sets the link slots and, when hero A is active, spawns the contact effect
   at the partner and sets the next state. */
void hero_pair_timer_pose_6344(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead10;
    s32 lo;
    s32 x;
    s32 y;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    lead10 = stepEnd - rate * 10;
    lo = mario->dy * rate + stepEnd;
    stepEnd += mario->dh * rate;
    stepStart = PATH_END;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lead10, 20, mario, luigi, target);
        PRESS_WINDOW(mario, lo, stepEnd, mario, A_BUTTON, 0, 0x14, 2, 0x14, -0x14, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_jitter_link_partner);
        return;
    }

    if (step_reached(mario, PATH_END))
        play_sound(0x55, -1);

    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_PIERCES |
                                   HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            x = target->baseX / 0x100 + target->ofsX + 6;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x70B, x, y, 0x14, target);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 6, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_sprite_active_place_target;
    }
}

/* Hero pair state: once hero A's sprite animation has finished, hero A (while active on the field)
 * plays action 5 / 0x2034 with sprite mode 0 and jumps (speed 0x400) to 9 px right of and 16 px
 * below its data's target, its arc peaking 32 px above the target height; then goes on to
 * hero_a_active_step_fx_anim. */
void hero_a_sprite_active_place_target(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *data;
    s32 x;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            /* the target is 8.8 fixed point */
            data = mario->part;
            x = data->homeX / 0x100 + 9;
            place_targets(mario, x, data->homeY / 0x100 + 16, data->homeZ / 0x100, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 32;
            set_motion_offsets(mario, 0x400);
        }
        self->state = hero_a_active_step_fx_anim;
    }
}

/* Hero pair state: moves hero A along the jump hero_a_sprite_active_place_target started; when it
 * lands, plays sound 0x2E, spawns effect 0x1E where A stands, gives A (while active on the field)
 * action 7 / 0x2034 with sprite mode 1, and goes on to jitter_place_a_hero_pair_place_both_finish. */
void hero_a_active_step_fx_anim(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        /* the position is 8.8 fixed point */
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = jitter_place_a_hero_pair_place_both_finish;
    }
}

/*
 * Hero pair state: once hero A's sprite animation has finished, for hero A and then hero B (each
 * only while active on the field) sends the hero to its data's target position (8.8 fixed point,
 * speed 0x400), sets the standing action (posed when it has a pose), faces it along its span,
 * clears its sprite mode and hands it to enter_finish_rebuild.
 */
void jitter_place_a_hero_pair_place_both_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        /* hero A */
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }

        /* hero B */
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Hero A's link step: marks the partner as linked, jitters hero A (a fixed table for the first few frames,
 * then random offsets within the jitter range), resolves the contact with the partner, spawns the spark
 * effect when the partner is hit or grounded, and hands the body on to the place-or-next state. */
void hero_a_jitter_link_partner(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;
    struct ActorPart *data;
    s32 raw;
    s32 jitterIdx;
    s32 jx;
    s32 jy;
    s32 x;
    s32 y;
    s32 tx;
    s32 ty;
    target->part->battleFlags.bits.staysUp = 1;
    raw = marioPart->body.u.timing + 1;
    marioPart->body.u.timing = raw;
    jitterIdx = raw & 0xFFF;
    if (jitterIdx <= 4)
    {
        marioPart->body.dy = gJitterTable2[jitterIdx * 2];
        marioPart->body.dh = gJitterTable2[(TIMING_COUNT(&marioPart->body) * 2) + 1];
    }
    else
    {
        s8 *range = gJitterRange2;
        if (range[0] < range[2])
        {
            jx = range[0] + rand_below(range[2] - range[0], mt19937_next());
        }
        else
        {
            jx = range[2] + rand_below(range[0] - range[2], mt19937_next());
        }
        marioPart->body.dy = jx;
        if (range[1] < range[3])
        {
            jy = range[1] + rand_below(range[3] - range[1], mt19937_next());
        }
        else
        {
            jy = range[3] + rand_below(range[1] - range[3], mt19937_next());
        }
        mario->dh = jy;
    }
    mario->statusArg.bits.value = 0;
    mario->statusExtra = 0x100;
    resolve_contact_action(mario, target, 0, 0,
                           HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_PIERCES |
                               HIT_REACHES | HIT_POPUP_ON_BODY);
    mario->count++;
    data = target->part;
    if ((data->hp > 0) || data->battleFlags.bits.staysUp)
    {
        tx = target->baseX;
        if (tx < 0)
        {
            tx += 0xFF;
        }
        x = tx;
        x = (x >> 8) + target->ofsX;
        ty = target->baseY;
        if (ty < 0)
        {
            if (mario)
            {
                ty += 0xFF;
            }
            else
            {
                ty += 0xFF;
            }
        }
        y = (ty >> 8) + target->ofsY;
        effect_spawn_at(0x2E93, x, y, 0, target);
    }
    if ((mario->mode.bits.side == SIDE_HERO) || (mario->mode.bits.side == SIDE_ENEMY))
    {
        sprite_set_action(mario, 6, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_phase_place_or_next;
}

/*
 * Hero pair state after a jitter hit: once hero A's animation has finished, ends the attack
 * (hero_a_clear_partner_flag_anim) when hero A has repeated the hit as often as gPhaseTable allows
 * for this level; otherwise sends hero A back up beside its data's target spot (32 above the ground,
 * speed 0x400) with action 5, keeps the repeat count and goes on to hero_pair_timer_step_080c7104.
 */
void hero_a_phase_place_or_next(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *data;
    s32 limit;
    s32 x;

    if (mario->sprite->flags.bits.animDone)
    {
        limit = gPhaseTable[gWorld->turnFlags.bits.brosLevel];
        if (limit != 0 && limit <= TIMING_COUNT(&marioPart->body))
        {
            if (ACTOR_ACTIVE(self))
                self->state = hero_a_clear_partner_flag_anim;
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                data = mario->part;
                x = data->homeX / 0x100 + 9;
                place_targets(mario, x, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
                mario->arcHeight = mario->baseZ / 0x100 + 0x20;
                set_motion_offsets(mario, 0x400);
            }
            if (ACTOR_ACTIVE(mario))
            {
                sprite_set_action(mario, 5, 0x2034, 0);
                mario->sprite->flags.bits.mode = ANIM_LOOP;
            }
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = hero_pair_timer_step_080c7104;
        }
    }
}

/* Hero pair timer step, the B-side variant: the marks of hero A's step set the window for hero B's
   pose on the B key, then at the end of the step it stops the partner, starts hero B's next
   action and hands over to hero_pair_b_advance_place_finish. */
void hero_pair_timer_step_080c7104(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead20;
    s32 stepLo;
    s32 oldMode;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    step_motion(mario);
    oldMode = TIMING_RESULT(mario) & 0xF;
    rate = mario->motionStart;
    lead20 = stepEnd - rate * 20;
    stepLo = mario->dy * rate + stepEnd;
    stepEnd += mario->dh * rate;
    stepStart = PATH_END;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if ((TIMING_RESULT(mario) & 0xF) == 0)
    {
        if (step_reached(mario, lead20))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_20(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario, stepLo, stepEnd))
        {
            set_body_part(luigi, 2, 0x18, -0x18, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                body_set_pose(2, luigi, 0, -0x28);
                obj_free_parts(luigi);
                press_mark_b_done();
                if (!press_others_open(2))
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
            }
            else if (mario->progress <= stepEnd && (gSys.keys[1].pressed & 3) != 0)
            {
                press_mark_b_done();
                if (!press_others_open(2))
                {
                    SET_TIMING_RESULT(mario, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                    body_set_pose(6, luigi, 0, -0x28);
                }
            }
        }
    }
    tmode = TIMING_RESULT(mario);
    if (tmode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_jitter_fx_b_step_start);
        return;
    }

    if (TIMING_RESULT(mario) == TIMING_MISSED && TIMING_RESULT(mario) != oldMode &&
        mario->progress < stepEnd && ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 8, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    if (mario->flags.motion.done)
    {
        play_sound(0x59, -1);
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            obj_stop(target);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0x2F);
        }
        self->state = hero_pair_b_advance_place_finish;
    }
}

/* Advances hero B's progress; once it is done, sends each active hero of the pair back to its
 * home spot, gives it its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_pair_b_advance_place_finish(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/*
 * State: hero A shakes: for frames 0-3 of its timer the offset comes from gJitterTable1 (x, y
 * pairs), after that it is random inside the box gJitterRange1 (x0, y0, x1, y1). Spawns effect
 * 0x2FE6 just left of A, gives B action 4 and starts a 4-step motion for B, then goes on to
 * hero_a_place_near_partner_if_b_active.
 */
void hero_a_jitter_fx_b_step_start(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 frame;
    s32 jitterX;
    s32 jitterY;

    /* timer bits 0-11: frames in this state */
    frame = TIMING_COUNT(mario);
    if (frame <= 3)
    {
        marioPart->body.dy = gJitterTable1[frame * 2];
        marioPart->body.dh = gJitterTable1[TIMING_COUNT(mario) * 2 + 1];
    }
    else
    {
        s8 *box = gJitterRange1;

        if (box[0] < box[2])
            jitterX = box[0] + rand_below(box[2] - box[0], mt19937_next());
        else
            jitterX = box[2] + rand_below(box[0] - box[2], mt19937_next());
        marioPart->body.dy = jitterX;

        if (box[1] < box[3])
            jitterY = box[1] + rand_below(box[3] - box[1], mt19937_next());
        else
            jitterY = box[3] + rand_below(box[1] - box[3], mt19937_next());
        mario->dh = jitterY;
    }
    effect_spawn_at(0x2FE6, mario->posX / 0x100 - 4, mario->posY / 0x100, mario->posZ / 0x100, mario);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 4, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        /* progress runs to 0x4000 in 4 steps */
        START_PATH(luigi, 4);
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = hero_a_place_near_partner_if_b_active;
}

/* Steps hero B's state stack and hero A's motion. Once hero B's flags bit 5 (active) is set: if hero A
 * is in mode 1 or 2 (mode bits 1-2), sends it to the partner's target point offset by the partner's
 * ofsX/ofsY/ofsZ plus (-10, +3, -21) pixels at speed 0x600, and plays action 4 of 0x2034 (looping)
 * when it still is; then keeps the low 12 bits of hero A's timer and goes on to
 * hero_a_jitter_step_alt_7d58. */
void hero_a_place_near_partner_if_b_active(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    step_motion(mario);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, target->baseX / 256 + target->ofsX - 10,
                          target->baseY / 256 + target->ofsY + 3, target->baseZ / 256 + target->ofsZ - 21,
                          -1);
            set_motion_start(mario, 0x600);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 4, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_jitter_step_alt_7d58;
    }
}

/* Hero A jitter step (the alternate layout): the step window is widened by the jitter
   offsets; B key or A key inside it sets the pose and the timer, a reached step ends it,
   and the link to the partner (or the pair step) comes next. */
void hero_a_jitter_step_alt_7d58(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepFull;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepFull = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    leadStep = stepEnd - rate * 12;
    stepLo = mario->dy * rate + stepEnd;
    stepEnd += mario->dh * rate;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadStep, 20, mario, luigi, target);
        PRESS_WINDOW(mario, stepLo, stepEnd, mario, A_BUTTON, 0, 0x14, 2, 0x14, -0x14, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    /* a timer mode above 1 inside the window links to the target */
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepFull, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_jitter_link_partner);
        return;
    }

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_pair_step_83f8;
    }
}

/* Hero A pair step: the step window is widened by the jitter offsets; the B key or A key
   inside it sets the pose and the timer, a reached step ends it, and a timer mode above 1
   links to the partner. Otherwise the A hero's contact is resolved and the partner flag
   is cleared, with a spark effect when the partner has the matching flags. */
void hero_a_pair_step_83f8(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepFull;
    s32 rate;
    s32 leadStep;
    s32 stepLo;
    s32 fxX;
    s32 fxY;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepFull = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    leadStep = stepEnd - rate * 12;
    stepLo = mario->dy * rate + stepEnd;
    stepEnd += mario->dh * rate;

    if (mario->progress < stepEnd)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadStep, 20, mario, luigi, target);
        PRESS_WINDOW(mario, stepLo, stepEnd, mario, A_BUTTON, 0, 0x14, 2, 0x14, -0x14, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, 0x14, -0x14, mario, luigi, target);
    }
    /* a timer mode above 1 inside the window links to the target */
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepFull, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_jitter_link_partner);
        return;
    }

    if (mario->flags.motion.done)
    {
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_PIERCES |
                                   HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            fxX = target->baseX / 0x100 + target->ofsX + 4;
            fxY = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x70B, fxX, fxY, 0x18, target);
        }
        self->state = hero_a_clear_partner_flag_anim;
    }
}

/* Once hero A's animation has finished: gives A (if active) action 5 of sprite 0x2034, then sends it
   to a spot just off its home position (9 px right, 0x10 px down) with its height 0x20 px above its
   target, at speed 0x400, and hands over to hero_a_active_step_fx_anim_alt. */
void hero_a_sprite_active_place_target_alt(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *data;
    s32 x;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            data = mario->part;
            x = data->homeX / 0x100 + 9;
            place_targets(mario, x, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x400);
        }
        self->state = hero_a_active_step_fx_anim_alt;
    }
}

/* Moves hero A until its motion is done, then plays sound slot 0x2E, spawns effect 0x1E at A's position,
 * gives A (if active) action 7 of sprite 0x2034 in play mode 1 and hands over to
 * jitter_place_a_hero_pair_place_both_finish_alt. */
void hero_a_active_step_fx_anim_alt(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = jitter_place_a_hero_pair_place_both_finish_alt;
    }
}

/*
 * Hero pair state: waits for hero A's current animation to end, then for hero A and then hero B
 * (each only in mode 2 or 4) sends the hero to its data's target position (8.8 fixed point,
 * speed 0x400), sets the standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces it along
 * its span, clears its sprite mode, clears its state and hands it to enter_finish_rebuild.
 */
void jitter_place_a_hero_pair_place_both_finish_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        /* hero A */
        HERO_RETURN_HOME(mario, 0x400);

        /* hero B */
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/* Clears the partner's bit 1 in its data's battleFlags and stops the partner when its hp is 0. Then, if hero A is
 * active, starts action 6 of sprite 0x2034 in play mode 1, and hands the body over to
 * hero_a_sprite_active_place_target_alt. */
void hero_a_clear_partner_flag_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    target->part->battleFlags.bits.staysUp = 0;
    if (target->part->hp == 0)
        obj_stop(target);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 6, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_sprite_active_place_target_alt;
}

/* Once hero B's sprite has flag 8 set: if hero B's mode bits 1-2 are 1 or 2 (it is on the field), starts
   animation 3 (0x2063) on hero B and sets its sprite mode to 1. Then hands this body over to
   hero_b_visible_anim_b_rate_a_alt. hero_pair_pose_a_anim is the same step for hero A. */
void hero_b_sprite_active_anim3_to_3bec(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 3, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_visible_anim_b_rate_a_alt;
    }
}

void hero_a_step_sprite_anim5_to_3754(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_active_link_place_finish;
    }
}

/* Once player B's sprite has finished its animation, and B is active on the field, plays
 * action 3 (sprite 0x2063) and sets the sprite's mode to 1; then moves on to
 * hero_b_visible_anim_b_rate_a. */
void hero_b_sprite_active_anim3_to_2f20(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 3, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_visible_anim_b_rate_a;
    }
}

void hero_a_sprite_active_anim8_to_2520(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    /* Hero A's animation has finished. If A is still on the field, it starts
       action 8 of sprite 0x2034 and clears its sprite mode bits. Then this
       state hands over to hero_pair_place_and_finish. */
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 8, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_place_and_finish;
    }
}

/* Steps hero B's body motion. Once its flag 0x20 is set (the motion is done), the state moves on to
   hero_b_set_rate_if_idle. */
void hero_b_step_active_to_176c(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    step_motion(&luigiPart->body);
    if (luigiPart->body.flags.motion.done)
        self->state = hero_b_set_rate_if_idle;
}

/* Starts a bros move with hero_pair_pose_setup_place_finish. */
u32 hero_pair_start_store_pose(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pair_pose_setup_place_finish);
    return 1;
}

/*
 * Ends a pair sequence: sets brosMove to 6 and the top two bits of the world's mode from two party flags,
 * draws B 0x10 layers below A, walks A to 8/16 pixels right/down of its data target and B to 10/16 pixels
 * left/up of its own, plays their arrive poses (A: 0x2034, B: 0x2063), lets A finish through
 * enter_finish_flag and hands over to hero_b_wait_idle.
 */
void hero_pair_pose_setup_place_finish(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *data;
    s32 x;

    gWorld->brosMove = 6;
    gWorld->mode.bits.advance =
        ((gParty->bros[1].hintHammer >> 1) & 1) + ((gParty->bros[1].advancedHammer >> 1) & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    luigi->drawDepth = mario->drawDepth - 0x10;
    play_sound(0x53, -1);

    /* A walks to its data target, 8 pixels right and 16 down */
    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        x = data->homeX / 0x100 + 8;
        place_targets(mario, x, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
        set_motion_start(mario, 0x200);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 0, 0x2034, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(mario))
    {
        mario->state = NULL;
        enter_finish_flag(mario);
    }

    /* B walks to its data target, 10 pixels left and 16 up */
    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        x = data->homeX / 0x100 - 10;
        place_targets(luigi, x, data->homeY / 0x100 - 0x10, data->homeZ / 0x100, -1);
        set_motion_start(luigi, 0x200);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_b_wait_idle;
}
