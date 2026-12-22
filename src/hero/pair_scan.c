/* Pair scan of the d-pad targets, the pair's height and follow steps, and the pair pose start. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_scan.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "hero/pair_child.h"
#include "hero/hero_inline.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Once hero A has no state function (idle), gives an active hero B rate 0x400 and clears its
   active flag, then sends this body on to hero_pair_b_active_slot_anim_next. */
void hero_b_step_rate_16_when_a_idle(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.state == 0)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            luigiPart->body.motionStart = DIV(PATH_END, 0x10);
            luigiPart->body.progress = 0;
            luigiPart->body.flags.bits.absTarget = 0;
        }
        self->state = hero_pair_b_active_slot_anim_next;
    }
}

/*
 * State: moves hero B along his step; once it ends plays sound 0xAF, an active B plays action 1 (0x2063) and
 * an active A goes back to action 0 of his current set, unflipped. The state goes on to
 * hero_b_visible_set_rate_20.
 */
void hero_pair_b_active_slot_anim_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0xAF, -1); /* plays sound 0xAF */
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
        self->state = hero_b_visible_set_rate_20;
    }
}

/*
 * State: waits for hero B's pose to finish, then plays sound 0x88 and, in body modes 2 and 4, gives B action
 * 0xA (0x2063) and restarts its move to its targets so that it takes 20 frames (rate 0x4000 / 20). B's timer
 * is kept to 12 bits and the state goes on to hero_b_step_c94a0.
 */
void hero_b_visible_set_rate_20(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x88, -1); /* plays sound 0x88 */
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0xA, 0x2063, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 20);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_c94a0;
    }
}

/* Hero B steps: frame and layer values when the step starts, a body part and pose on the B key
   inside the window, the reached step or the A/B keys end it; then the rate for the next state. */
void hero_b_step_c94a0(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepStart;
    s32 timerMode;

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
        PRESS_SLOW_DOWN(luigi, stepStart, 40, mario, luigi, target);
        PRESS_WINDOW(luigi, stepStart, stepEnd, luigi, B_BUTTON, 0, 0x14, 3, 0, -0x28, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    /* a timer mode above 1 inside the window starts the step-2 animation */
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_anim_start_step2);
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
    self->state = hero_b_active_fx_a_anim;
}

/* Once hero B's progress run ends: plays sound 0x7E, starts hero A's action 9 (0x2034) in play mode 1
 * if A is in play, spawns effect 0 on hero A and moves on to hero_b_sprite_active_start_step. */
void hero_b_active_fx_a_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7E, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 9, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0, POS_PX(mario), mario);
        self->state = hero_b_sprite_active_start_step;
    }
}

/* Once hero B's animation finishes: plays sound 0xAF, starts B's action 7 (0x2063) and a 35-frame
 * progress run (rate 0x4000 / 35), then moves on to hero_a_active_place_partner_fx. */
void hero_b_sprite_active_start_step(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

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
        self->state = hero_a_active_place_partner_fx;
    }
}

/* Once hero B's progress run ends: plays sound 0x7E with an effect on hero A, sends A to 10 px left
 * of its partner's target at speed 0x400 in action 0xA (0x2034), then moves on to
 * hero_b_step_link_partner_fx. */
void hero_a_active_place_partner_fx(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7E, -1);
        effect_spawn_at(0, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, target->baseX / 0x100 + target->ofsX - 0xA,
                          target->baseY / 0x100 + target->ofsY, target->baseZ / 0x100, -1);
            set_motion_start(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xA, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_step_link_partner_fx;
    }
}

/* Despite the name, moves hero A (sent off by hero_a_active_place_partner_fx) towards its partner.
 * Once the motion is done: plays sound 0x63, resets A's scale, resolves A's contact with the
 * partner and counts it, puts effect 0 on the partner if its data has hp > 0 or staysUp,
 * plays A's action 0xB (0x2034) and moves on to hero_a_sprite_active_target_or_next. */
void hero_b_step_link_partner_fx(struct Actor *self)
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
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(0) |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            effect_spawn_at(0, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY, 0,
                            target);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xB, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_sprite_active_target_or_next;
    }
}

/* Waits for hero A's animation to end. If A stands at ground level (targetZ 0), A's own state
 * becomes hero_pair_finish_place_both; otherwise A hops back down to 0x3A px left of its target
 * (arc height targetZ + 8) and this state moves on to hero_a_step_range_pose_fx. */
void hero_a_sprite_active_target_or_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (mario->baseZ == 0)
        {
            if (ACTOR_ACTIVE(mario))
            {
                mario->state = hero_pair_finish_place_both;
            }
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                place_targets(mario, mario->baseX / 0x100 + mario->ofsX - 0x3A,
                              mario->baseY / 0x100 + mario->ofsY, 0, -1);
                mario->arcHeight = mario->baseZ / 0x100 + 8;
                set_motion_offsets(mario, 0x500);
            }
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = hero_a_step_range_pose_fx;
        }
    }
}

/* State step for hero A: moves along its motion. Once the progress passes the turn point of the move it
 * switches to action 6, and when the motion ends it clears slot 0x2E, switches to action 8, spawns effect
 * 0x33 at its position and the next state is hero_pair_pose_a_anim. */
void hero_a_step_range_pose_fx(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    step_motion(mario);
    if (arc_mark_reached(mario) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, HERO_LAND, SPRITE_MARIO, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0x33, POS_PX(mario), mario);
        self->state = hero_pair_pose_a_anim;
    }
}

/* Waits for hero A's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_finish_place_both(struct Actor *self)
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

/* Pair-move state: hero B, if on the field, takes action 2 (animation 0x2063, played once) and
   starts a 2-frame progress timer; hero_b_active_fx_a_step_rate waits for it to run out. */
void hero_b_anim_start_step2(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 2, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 2);
    }
    self->state = hero_b_active_fx_a_step_rate;
}

/* Waits for hero B's progress timer; once it has run out, spawns effect 0x2FE6 at hero A, sets
   slot 0x7C, starts a 24-frame progress timer on hero A and goes on with
   hero_a_active_place_b_anim_fx. */
void hero_b_active_fx_a_step_rate(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2FE6, POS_PX(mario), mario);
        play_sound(0x7C, -1);
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 24);
        }
        self->state = hero_a_active_place_b_anim_fx;
    }
}

/* Grows hero A's sprite back to normal size while its progress runs; when it's
   done, hero B jumps onto hero A's target, both heroes take their next pose, an
   effect is spawned at hero A and hero B's state moves on to its step window. */
void hero_a_active_place_b_anim_fx(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    u16 height;

    state_stack_advance_progress(mario);
    /* 0x100 is normal size */
    mario->sprite->scaleY = 0x110 - mario->progress / 0x40;
    if (mario->flags.motion.done)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY, 6,
                          -1);
            height = 0x3C;
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x399);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 6, 0x2053, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        mario->sprite->scaleY = 0x100;
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        effect_spawn_at(0x2FF9, POS_PX(mario), mario);
        mario->work.press.hits = 0;
        mario->work.press.stage = 1;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_window_a568;
    }
}

/* Hero B steps toward hero A: its progress advances and its scale follows its height. Inside the step
   window the A key sets the top nibble of its timer (a pending command, low 12 bits kept). A pending
   command of 2 counts a hit on hero A (press.hits) and sets hero A's pose and effects at two marks of that
   count; at the end of the step hero B takes hero A's height and passes to hero_pair_z_step_place_partner. */
void hero_b_step_window_a568(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepStart;
    s32 stepEnd;
    s32 timerMode;
    s32 limit;
    s32 firstMark;
    s32 secondMark;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepStart = 0;
    stepEnd = PATH_END;
    step_motion(luigi);

    if (luigi->posZ < luigi->baseZ && luigi->posZ / 0x100 < 0x10)
        mario->sprite->scaleY = DIV(luigi->posZ, 0x10);

    if (luigi->progress < stepEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        if (step_reached(luigi, 0))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_40(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(luigi, stepStart, stepEnd))
        {
            set_body_part(mario, 1, 0x16, 0, 1);
            if ((gSys.keys[1].pressed & 1) != 0)
                SET_TIMING_RESULT(luigi, TIMING_HIT);
        }

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, stepEnd))
            {
                press_mark_a_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(mario);
            }
            else if (luigi->progress <= stepEnd)
            {
                if ((gSys.keys[1].pressed & 1) != 0 || (gSys.keys[1].pressed & 3) != 0)
                {
                    press_mark_a_done();
                    if (!press_b_open())
                    {
                        SET_TIMING_RESULT(luigi, TIMING_MISSED);
                        body_speed_reset(mario, luigi, target);
                        display_flush();
                        obj_free_parts(mario);
                    }
                }
            }
        }
    }
    timerMode = TIMING_RESULT(luigi);

    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepStart, stepEnd) && timerMode == TIMING_HIT)
    {
        mario->work.press.hits++;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        if (gWorld->turnFlags.bits.brosLevel == 0)
        {
            limit = 3 - DIV(0x3C, mario->work.press.hits + 0x14);
            if (limit > 3)
                limit = 3;
            firstMark = DIV(3, 3);
            secondMark = DIV(8, 3);
        }
        else if (gWorld->turnFlags.bits.brosLevel == 1)
        {
            limit = 10 - DIV(200, mario->work.press.hits + 0x14);
            if (limit > 6)
                limit = 6;
            firstMark = DIV(6, 3);
            secondMark = DIV(0xE, 3);
        }
        else
        {
            limit = 13 - DIV(0x104, mario->work.press.hits + 0x14);
            if (limit > 9)
                limit = 9;
            firstMark = DIV(9, 3);
            secondMark = DIV(0x14, 3);
        }
        if (mario->work.press.stage < limit + 1)
        {
            mario->work.press.stage++;
            body_set_pose(1, mario, 0x16, -0x18);
            if (mario->work.press.stage == firstMark + 1)
            {
                effect_spawn_at(0x2FF9, POS_PX(mario), mario);
                if (ACTOR_ACTIVE(mario))
                {
                    sprite_set_action(mario, 1, 0x2035, 0);
                    mario->sprite->flags.bits.mode = ANIM_LOOP;
                }
            }
            if (mario->work.press.stage == secondMark + 1)
            {
                effect_spawn_at(0x2FF9, POS_PX(mario), mario);
                if (ACTOR_ACTIVE(mario))
                {
                    sprite_set_action(mario, 2, 0x2035, 0);
                    mario->sprite->flags.bits.mode = ANIM_LOOP;
                }
            }
        }
    }

    if (luigi->flags.motion.done)
    {
        body_speed_reset(mario, luigi, target);
        display_flush();
        obj_free_parts(mario);
        luigi->posZ = mario->posZ - ((0x100 - mario->sprite->scaleY) << 4);
        sprite_set_action(luigi, mario->sprite->anim, 0x2064, mario->sprite->frame);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = hero_pair_z_step_place_partner;
    }
}

/*
 * State: hero A's sprite grows back to full size (scale 0x100) by 0x10 a frame while hero B rises a pixel a
 * frame; once A is full size, B is back at Z 0. Then, in body modes 2 and 4, A starts moving (from rest,
 * accelerating by 0x33) to the partner's target plus its offsets, sound 0x8C plays and the state goes on to
 * hero_pair_follow_ae14.
 */
void hero_pair_z_step_place_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        luigi->posZ += 0x100; /* 1 pixel */
        if (mario->sprite->scaleY > 0x100)
        {
            mario->sprite->scaleY = 0x100;
            luigi->posZ = 0;
        }
    }
    else
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          0, -1);
            set_motion_speed_aux(mario, 0, 0x33);
        }
        play_sound(0x8C, -1); /* play sound 0x8C at the current volume */
        self->state = hero_pair_follow_ae14;
    }
}

/* Hero B follows hero A's position while the pair is linked. Each frame A counts down its press
   counter, playing the effects and poses at the first and last counts. When the counter runs out
   A settles and the pair's state moves on; otherwise the link is kept and the state moves to
   the apply step. */
void hero_pair_follow_ae14(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *other;
    s32 first;
    s32 last;
    s32 i;

    step_motion_scaled(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    if (!marioPart->body.flags.motion.done)
    {
        marioPart->body.u.dx = mario->baseX - mario->posX;
        marioPart->body.dy = mario->baseY - mario->posY;
    }
    if (!marioPart->body.flags.motion.done)
        return;

    effect_spawn_at(0x2FF9, POS_PX(mario), mario);
    marioPart->body.work.press.stage--;
    if (gWorld->turnFlags.bits.brosLevel == 0)
    {
        first = DIV(3, 3);
        last = DIV(8, 3);
    }
    else if (gWorld->turnFlags.bits.brosLevel == 1)
    {
        first = DIV(10, 3);
        last = DIV(0x16, 3);
    }
    else
    {
        first = DIV(13, 3);
        last = DIV(0x1C, 3);
    }
    if (mario->work.press.stage == last)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 1, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        sprite_set_action(luigi, mario->sprite->anim, 0, 0);
    }
    if (mario->work.press.stage == first)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        sprite_set_action(luigi, mario->sprite->anim, 0, 0);
    }
    play_sound(0x55, -1);
    i = 0;
    while (1)
    {
        other = &gWorld->slots[i]->body;
        if (other != target && other->mode.bits.side == SIDE_ENEMY &&
            !other->part->attackFlags.bits.untargetable)
            break;
        if (++i >= 6)
        {
            target->part->battleFlags.bits.staysUp = 1;
            break;
        }
    }
    if (mario->work.press.stage <= 0)
        target->part->battleFlags.bits.staysUp = 1;
    body_set_pose(2, luigi, 0, -0x30);
    mario->statusArg.bits.value = 0;
    mario->statusExtra = 0x100;
    resolve_contact_action(mario, target, 0, 0,
                           HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(1) | HIT_PIERCES |
                               HIT_REACHES | HIT_POPUP_ON_BODY);
    mario->count++;
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        switch (self->sprite->anim)
        {
        case 0:
        {
            s32 x = target->baseX / 0x100 + target->ofsX;
            s32 y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x2E65, x, y, 0, target);
            break;
        }
        case 1:
        {
            s32 x = target->baseX / 0x100 + target->ofsX;
            s32 y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x2E7A, x, y, 0, target);
            break;
        }
        case 2:
        {
            s32 x = target->baseX / 0x100 + target->ofsX;
            s32 y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x2E93, x, y, 0, target);
            break;
        }
        default:
            effect_spawn_at(0, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY, 0,
                            target);
            break;
        }
        if (target->part->battleFlags.bits.staysUp && target->part->hp <= 0)
            mario->work.press.stage = 0;
    }
    if (mario->work.press.stage <= 0)
    {
        mario->work.press.stage = 0;
        mario->u.dx = -SQRT((mario->u.dx / 64) * mario->u.dx + mario->dy * (mario->dy / 64)) * 8;
        mario->dy = 0;
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 9, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 9, 0x2064, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(self))
            self->state = hero_a_jitter_dx_step_anim;
    }
    else
    {
        mario->work.press.hits = 40;
        mario->work.vars[1] = partner_scan_flags(luigi);
        if (mario->work.vars[1] != 0)
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        self->state = hero_a_jitter_apply_partner;
    }
}

/*
 * State: hero A slides with hero B on top of it, its velocity decaying to 90% a frame. While a
 * cursor is shown over B, B aims (hero_pair_find_partner); a press of A, B or the D-pad hides the
 * cursor and makes B's target A's. When the slide's frames run out the cursor goes and, in body
 * modes 2 and 4, the state goes on to hero_pair_z_step_place_partner.
 */
void hero_a_jitter_apply_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work.vars[1] != 0)
    {
        set_body_part(luigi, mario->work.vars[1], 0, -0x30, 0);
    }
    /* timer and jitterY are the slide's X and Y velocity */
    mario->u.dx = mario->u.dx * 0xE6 / 0x100;
    mario->dy = mario->dy * 0xE6 / 0x100;
    mario->posX += mario->u.dx;
    luigi->posX = mario->posX;
    mario->posY += mario->dy;
    luigi->posY = mario->posY;
    if (mario->work.vars[1] != 0)
    {
        hero_pair_find_partner(luigi);
        if ((gSys.keys[1].held & 0xF3) != 0) /* A, B or the D-pad */
        {
            mario->work.vars[1] = 0;
            if (mario->target != luigi->target)
            {
                mario->target = luigi->target;
            }
            obj_free_parts(luigi);
            display_flush();
        }
    }
    if (mario->work.vars[0] > 0)
    {
        mario->work.vars[0]--;
    }
    else
    {
        obj_free_parts(luigi);
        display_flush();
        if (ACTOR_ACTIVE(self))
        {
            self->state = hero_pair_z_step_place_partner;
        }
    }
}

/*
 * Slides hero A, with hero B on top of it, along X: the velocity decays to 90% a frame, but
 * while 10% of the distance from A's target + 0x3C pixels to the partner's target is further
 * left, it moves half way there. Once A is down to under a pixel a frame it plays action 4
 * (0x2035) on A and action 8 (0x2053) on B, restarts B's motion (rate 0x4000 / 14), keeps B's
 * timer to 12 bits and goes on to hero_b_step_window_cb508. Actions only play in body modes 2
 * and 4.
 */
void hero_a_jitter_dx_step_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 stopX = mario->baseX + 0x3C00;
    s32 pull = (target->baseX - stopX) * 25 / 0x100;

    mario->u.dx = mario->u.dx * 0xE6 / 0x100;
    if (pull < mario->u.dx)
    {
        mario->u.dx = (mario->u.dx + pull) / 2;
    }
    mario->posX += mario->u.dx;
    luigi->posX = mario->posX;
    if (mario->u.dx >= -256)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 4, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 8, 0x2053, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 14);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_window_cb508;
    }
}

/*
 * Hero B's step window: while B's progress sits inside the window (0 to 0x4000 of its step) it
 * frames the pair, shows the cursor tiles, and reads the pad. Pressing A or B ends the pose
 * (action 7 or 6), frees its parts and sets the timer to 0x1000 or 0x2000. When the window
 * ends or the pair finishes, hero A's slide is cancelled and B moves on to the place-target
 * and pose states (hero_b_step_in_range_pose_fx when done). A timer above 1 hands off to
 * hero_pair_prepare_anim.
 */
void hero_b_step_window_cb508(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 windowStart;
    s32 windowEnd;
    s32 tmode;
    u16 height;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    windowStart = 0;
    windowEnd = PATH_END;
    state_stack_advance_progress(luigi);

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        if (luigi->progress < windowEnd)
            luigi->flags.bits.absTarget = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, windowStart))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_20(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                sprite_objects_draw_obj_tiles(0x4C, 0xC);
            }

            if (step_in_window(luigi, windowStart, windowEnd))
            {
                set_body_part(luigi, 0xFF000002, -0x18, -0x30, 0);
                if ((gSys.keys[1].pressed & 2) != 0)
                {
                    body_set_pose(7, luigi, -0x2B, -0x28);
                    obj_free_parts(luigi);
                    press_mark_b_done();
                    if (!press_others_open(2))
                    {
                        body_speed_reset(mario, luigi, target);
                        display_flush();
                    }
                    SET_TIMING_RESULT(luigi, TIMING_HIT);
                }
            }

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                if (step_reached(luigi, windowEnd))
                {
                    press_mark_b_done();
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                }
                else if (luigi->progress <= windowEnd)
                {
                    if ((gSys.keys[1].pressed & 0xFF000002) != 0 || (gSys.keys[1].pressed & 3) != 0)
                    {
                        press_mark_b_done();
                        if (!press_others_open(0xFF000002))
                        {
                            SET_TIMING_RESULT(luigi, TIMING_MISSED);
                            body_speed_reset(mario, luigi, target);
                            display_flush();
                            obj_free_parts(luigi);
                            body_set_pose(6, luigi, -0x2B, -0x28);
                        }
                    }
                }
            }
        }
        tmode = TIMING_RESULT(luigi);
        if (tmode != TIMING_PENDING && step_in_window(luigi, windowStart, windowEnd) && tmode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, hero_pair_prepare_anim);
            return;
        }
    }

    if (luigi->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            obj_stop(target);
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 10);
        }
        if (ACTOR_ACTIVE(mario))
            mario->state = hero_a_active_place_target_anim;
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 0x32,
                          luigi->baseY / 0x100 + luigi->ofsY + 0x14, 0, -1);
            height = 0x28;
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x500);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_FALL);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_step_in_range_pose_fx;
    }
}

// Moves hero B on along its motion. Once the motion's progress reaches the point
// (ground << 14) / dhStep (with step not past it) it plays action 6; when the motion ends it
// plays sound 0x2E and action 8, spawns effect 0x33 at hero B and goes on to
// hero_b_sprite_active_place_finish. The actions are only played in body modes 2 and 4.
void hero_b_step_in_range_pose_fx(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    s32 reached;
    s32 point;
    s32 progress;
    s32 whole;
    s32 part;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    step_motion(luigi);
    whole = luigiPart->body.dhStep;
    part = luigiPart->body.ground;
    point = DIV(part << 14, whole);
    if (luigiPart->body.timer <= point)
    {
        progress = actor_progress(&luigiPart->body);
        reached = 1;
        if (progress >= point)
            goto reached_done;
    }
    reached = 0;
reached_done:
    if (reached && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_LAND);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0x33, POS_PX(luigi), luigi);
        self->state = hero_b_sprite_active_place_finish;
    }
}

/* Once hero B's animation has finished: plays sound 0x53, sends hero B back to its home spot, gives it
   its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_b_sprite_active_place_finish(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *sprite;
    s32 flip;
    struct PathEnds *span;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            sprite = luigi->sprite;
            flip = 0;
            span = PATH_ENDS(luigi->targetX);

            if (span->from >= span->to)
            {
                flip = 1;
            }
            sprite->oam.bits.flipX = flip;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* State of hero A: advances its body's progress; once done, plays sound 0x2B and, while the body is
 * active, sends it to 30 left and 10 up of where it stands (position 24.8 fixed point plus its
 * ofsX/ofsY), at height 0x24 with motion 0x480, and starts sprite action 0x2035. Then waits in
 * hero_pair_anim_a_wait. */
void hero_a_active_place_target_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    u16 height;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2B, -1); /* plays sound 0x2B */
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, mario->baseX / 0x100 + mario->ofsX - 30,
                          mario->baseY / 0x100 + mario->ofsY - 10, 0, -1);
            height = 0x24;

            mario->arcHeight = height;
            set_motion_offsets(mario, 0x480);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_pair_anim_a_wait;
    }
}

/* Hero A's counterpart of hero_b_sprite_active_place_finish: once hero A's sprite has finished its animation,
 * plays sound 0x53 (play_sound queues a song, -1 keeps the volume) and, while hero A is in mode 2 or 4,
 * sends it back to its data's target point, gives it its standing action (SPRITE_MARIO_REST, or
 * SPRITE_LUIGI_REST when it has a pose index) facing by its span, clears its state and rebuilds it with
 * enter_finish_rebuild. */
void hero_a_sprite_active_place_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Sprite *sprite;
    s32 flip;
    struct PathEnds *span;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            sprite = mario->sprite;
            flip = 0;
            span = PATH_ENDS(mario->targetX);

            if (span->from >= span->to)
            {
                flip = 1;
            }
            sprite->oam.bits.flipX = flip;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }
    }
}

/*
 * Chooses the target the Bros aim at (body->partner) among the 6 slots of gWorld->objList.
 * When there is no target, or it is no longer active (mode & 6 == 4), one of the active,
 * selectable slots is picked at random (each new candidate replaces the pick with chance 1/seen).
 * Otherwise a D-pad press moves the target: of the active slots lying ahead in the pressed
 * direction, the one with the smallest (along^2 + across^2) / along wins, i.e. the nearest one,
 * preferring those straight ahead.
 */
void hero_pair_find_partner(struct Actor *self)
{
    struct Actor *target = self->target;
    s32 along;
    s32 across;
    s32 fromX;
    s32 fromY;
    s32 bestScore;
    s32 slot;

    if (target == NULL || target->mode.bits.side != SIDE_ENEMY)
    {
        u32 seen = 0;
        s32 k;

        for (k = 0; k < 6; k++)
        {
            struct Actor *cand = &gWorld->slots[k]->body;

            if (cand->mode.bits.side == SIDE_ENEMY && !cand->part->attackFlags.bits.untargetable)
            {
                seen++;
                if (rand_below(seen, mt19937_next()) == 0)
                {
                    self->target = cand;
                }
            }
        }
    }
    else
    {
        if ((gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) == 0)
        {
            return;
        }
        fromX = target->baseX / 0x100 + target->part->setup->ofsX;
        fromY = target->baseY / 0x100 + target->part->setup->ofsY;
        bestScore = 0x7FFFFFFF;
        for (slot = 0; slot <= 5; slot++)
        {
            struct ActorPart *obj = gWorld->slots[slot];
            s32 dpad = gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN);

            switch (dpad)
            {
            case DPAD_UP:
                along = fromY - (obj->body.baseY / 0x100 + obj->setup->ofsY);
                across = (obj->body.baseX / 0x100 + obj->setup->ofsX) - fromX;
                break;
            case DPAD_DOWN:
                along = (obj->body.baseY / 0x100 + obj->setup->ofsY) - fromY;
                across = (obj->body.baseX / 0x100 + obj->setup->ofsX) - fromX;
                break;
            case DPAD_LEFT:
                along = fromX - (obj->body.baseX / 0x100 + obj->setup->ofsX);
                across = (obj->body.baseY / 0x100 + obj->setup->ofsY) - fromY;
                break;
            case DPAD_RIGHT:
                along = (obj->body.baseX / 0x100 + obj->setup->ofsX) - fromX;
                across = (obj->body.baseY / 0x100 + obj->setup->ofsY) - fromY;
                break;
            }
            if (!obj->attackFlags.bits.untargetable && obj->body.mode.bits.side == SIDE_ENEMY)
            {
                s32 score = along * along + across * across;

                if (along > 0)
                {
                    score = DIV(score, along);
                    if (bestScore > score)
                    {
                        bestScore = score;
                        self->target = &obj->body;
                    }
                }
            }
        }
    }
}

/* Which d-pad directions lead from the current target (body->partner) to another one: for
   each direction, the six world objects ahead of it are scored by distance² / distance ahead
   (smaller is better), and the direction's key bit is set when the best one isn't the
   current target. */
u32 partner_scan_flags(struct Actor *self)
{
    u32 dirs = 0;
    struct Actor *best;
    s32 originX;
    s32 originY;
    s32 bestScore;

    best = self->target;
    originX = best->baseX / 0x100 + best->part->setup->ofsX;
    originY = best->baseY / 0x100 + best->part->setup->ofsY;

    bestScore = 0x7FFFFFFF;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct ActorPart *cand = gWorld->slots[i];
            s32 ahead = originY - (cand->body.baseY / 0x100 + cand->setup->ofsY);
            s32 side = (cand->body.baseX / 0x100 + cand->setup->ofsX) - originX;
            s32 score;

            if (cand->attackFlags.bits.untargetable)
                continue;
            if (cand->body.mode.bits.side != SIDE_ENEMY)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = DIV(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != self->target)
        dirs |= DPAD_UP;
    bestScore = 0x7FFFFFFF;
    best = self->target;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct ActorPart *cand = gWorld->slots[i];
            s32 ahead = (cand->body.baseY / 0x100 + cand->setup->ofsY) - originY;
            s32 side = (cand->body.baseX / 0x100 + cand->setup->ofsX) - originX;
            s32 score;

            if (cand->attackFlags.bits.untargetable)
                continue;
            if (cand->body.mode.bits.side != SIDE_ENEMY)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = DIV(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != self->target)
        dirs |= DPAD_DOWN;
    bestScore = 0x7FFFFFFF;
    best = self->target;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct ActorPart *cand = gWorld->slots[i];
            s32 ahead = originX - (cand->body.baseX / 0x100 + cand->setup->ofsX);
            s32 side = (cand->body.baseY / 0x100 + cand->setup->ofsY) - originY;
            s32 score;

            if (cand->attackFlags.bits.untargetable)
                continue;
            if (cand->body.mode.bits.side != SIDE_ENEMY)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = DIV(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != self->target)
        dirs |= DPAD_LEFT;
    bestScore = 0x7FFFFFFF;
    best = self->target;
    {
        s32 i;
        for (i = 0; i < 6; i++)
        {
            struct ActorPart *cand = gWorld->slots[i];
            s32 ahead = (cand->body.baseX / 0x100 + cand->setup->ofsX) - originX;
            s32 side = (cand->body.baseY / 0x100 + cand->setup->ofsY) - originY;
            s32 score;

            if (cand->attackFlags.bits.untargetable)
                continue;
            if (cand->body.mode.bits.side != SIDE_ENEMY)
                continue;
            score = ahead * ahead + side * side;
            if (ahead <= 0)
                continue;
            score = DIV(score, ahead);
            if (bestScore <= score)
                continue;
            bestScore = score;
            best = &cand->body;
        }
    }
    if (best != self->target)
        dirs |= DPAD_RIGHT;

    return dirs;
}

/* Party flag bytes read as bits 0-5 and as bits 2-7 (see hero/pair_child.c PoseByte47/49) */

// Pair move, first step: sets the top two bits of the world's mode byte, puts hero A's byte 0x75
// (the draw depth) 8 below hero B's, and switches both drawn heroes to action 5 (anims 0x2035 for
// A, 0x2064 for B, looping); hero_pair_anim_b_rate10 follows.
void hero_pair_prepare_anim(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->drawDepth = luigi->drawDepth - 8;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 5, 0x2035, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 5, 0x2064, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_pair_anim_b_rate10;
}

// Pair move, second step: once hero B's animation from hero_pair_prepare_anim ends, plays sound
// 0x88, switches both drawn heroes to action 6 (anims 0x2035 for A, 0x2064 for B), starts a
// 10-frame motion for hero B and goes on to hero_pair_b_step_cc7a0.
void hero_pair_anim_b_rate10(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x88, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 6, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 6, 0x2064, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            // Motion over 10 frames: progress runs to 0x4000 in steps of rate.
            START_PATH(luigi, 10);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_pair_b_step_cc7a0;
    }
}

/* Hero pair B step: the B hero's window runs from the step start to the full step; the A
   key inside it moves the A hero into its pose and sets the timer, a reached step or a
   key ends it, and a timer mode above 1 hands over to the rate-8 animation. */
void hero_pair_b_step_cc7a0(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepStart;
    s32 stepFull;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepStart = 0;
    stepFull = PATH_END;
    state_stack_advance_progress(luigi);

    if (luigi->progress < stepFull)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, stepStart, 20, mario, luigi, target);
        PRESS_WINDOW(luigi, stepStart, stepFull, mario, A_BUTTON, -0x1C, -0xC, 2, -0x28, -0x18, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepFull, mario, A_BUTTON, -0x28, -0x18, mario, luigi, target);
    }
    /* a timer mode above 1 inside the window starts the rate-8 animation */
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepStart, stepFull) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_pair_anim7_b_rate8);
        return;
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x32, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 8, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 8, 0x2064, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0x10);
        }
        self->state = hero_pair_link_b_fx_rate20;
    }
}

/* Hero B's hit on its target (body->partner): once B's motion is done, sound 0x63, the target's link
   bit is cleared and attack 0x040322AB applied. A target that survives gets effect 0x71F at height
   0x10. B then takes a 20-frame step and the pair goes on to pair_scan_hero_pair_place_both_finish. */
void hero_pair_link_b_fx_rate20(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x63, -1);
        target->part->battleFlags.bits.staysUp = 0;
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(2) |
                                   HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 x = (target->baseX / 256) + target->ofsX;
            s32 y = (target->baseY / 256) + target->ofsY;
            effect_spawn_at(0x71F, x, y, 0x10, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 20);
        }
        self->state = pair_scan_hero_pair_place_both_finish;
    }
}

// Advances hero B's motion; once it has finished, puts hero B and then hero A back on
// their home positions in their idle pose (facing by their span) and lets each finish its turn.
void pair_scan_hero_pair_place_both_finish(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    state_stack_advance_progress(luigi);
    /* flags bit 5: the motion has finished */
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x53, -1);

        /* Hero B: back home (pixels, rounded towards zero), idle pose, done. */
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        HERO_REST_AND_END(luigi);

        /* Hero A: the same. */
        HERO_RETURN_HOME(mario, 0x400);
    }
}

// Pair move, wind-up for hero B's strong hit: switches both drawn heroes to action 7 (anims
// 0x2035 for A, 0x2064 for B) in sprite mode 1, starts an 8-frame motion for hero B and goes
// on to hero_pair_link_b_fx_rate20_alt.
void hero_pair_anim7_b_rate8(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(&marioPart->body))
    {
        sprite_set_action(mario, 7, 0x2035, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 7, 0x2064, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        // Motion over 8 frames: progress runs to 0x4000 in steps of rate.
        START_PATH(luigi, 8);
    }
    self->state = hero_pair_link_b_fx_rate20_alt;
}

/* Hero B's strong hit on its target (body->partner): once B's motion is done, sound 0x55, the
   target's link bit is cleared and attack 0x050323AB applied. A target that survives gets effect
   0x2F6F (0x2E93 when its effect descriptor's upper nibble at 0x1C is 0). B then takes a 20-frame
   step and the pair goes on to pair_scan_hero_pair_place_both_finish_alt. */
void hero_pair_link_b_fx_rate20_alt(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;
    u32 effectId;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x55, -1);
        target->part->battleFlags.bits.staysUp = 0;
        luigi->statusArg.bits.value = 0x50;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(3) |
                                   HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_DOWNS | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 x = (target->baseX / 256) + target->ofsX;
            s32 y = (target->baseY / 256) + target->ofsY;
            u32 kind = target->part->template->status.byte >> 4;
            effectId = 0x2F6F;
            if (kind == 0)
            {
                effectId -= 0xDC;
            }
            effect_spawn_at(effectId, x, y, 0, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 20);
        }
        self->state = pair_scan_hero_pair_place_both_finish_alt;
    }
}

/*
 * Moves hero B on; once its motion is done (sound 0x53), sends hero B and then hero A back
 * to their home positions (data->target, in pixels) at speed 0x400, each in its standing pose
 * (0x2002, or 0x204F when it has a pose index) facing the way its span says, and leaves both
 * waiting in enter_finish_rebuild for the walk to end.
 */
void pair_scan_hero_pair_place_both_finish_alt(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x53, -1);

        /* hero B */
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        HERO_REST_AND_END(luigi);

        /* hero A */
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Waits for hero A's body to finish its motion. Once hero A's flag 0x20 is set, it releases the slot-0x2E
   value, sets hero A to the wait-for-place animation (0xA, 0x2035) unless it is in a locked mode, and hands
   the body over to hero_a_sprite_active_place_finish. */
void hero_pair_anim_a_wait(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0xA, 0x2035, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_sprite_active_place_finish;
    }
}

/* Pair pose A: when hero A's sprite has finished its animation, starts the drawn pose (action 8,
 * anim 0x2034) if hero A is in an active mode, then moves the pair on to hero_pair_finish_place_both. */
void hero_pair_pose_a_anim(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 8, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_finish_place_both;
    }
}

/* Steps hero B's motion. Once hero B's flag 0x20 is set (its motion has finished), hands body on to
 * hero_b_step_rate_16_when_a_idle. */
void hero_b_wait_idle(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    step_motion(&luigiPart->body);
    if (luigiPart->body.flags.motion.done)
    {
        self->state = hero_b_step_rate_16_when_a_idle;
    }
}

/* Starts a bros move with hero_pair_pose_b_mode. */
u32 hero_pair_init_pose_partner(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pair_pose_b_mode);
    return 1;
}

/* Sets up the hero pair for the pose mode: sets the party flags in the world mode, places both heroes
   at their targets beside the tracked object, starts their motion and their pose, sets each sprite's
   flip from its span, and hands over to hero_a_anim_reset_mirror. */
void hero_pair_pose_b_mode(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    gWorld->brosMove = 3;
    gWorld->mode.bits.advance = (gParty->bros[0].hintHand & 1) + (gParty->bros[0].advancedHand & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        place_targets(luigi, obj_last_x(tracked_obj()) + 0xC, obj_last_y(tracked_obj()) + 0x64, 0, -1);
        set_motion_start(luigi, 0x200);
    }
    luigi->targetY = ((target->baseY / 0x100) << 16) | (u16)(luigi->baseY / 0x100);
    HERO_REST_AND_END(luigi);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, obj_last_x(tracked_obj()) + 0x50, obj_last_y(tracked_obj()) + 0x64, 0, -1);
        set_motion_start(mario, 0x200);
    }
    mario->targetY = ((target->baseY / 0x100) << 16) | (u16)(mario->baseY / 0x100);
    if (ACTOR_ACTIVE(mario))
    {
        HERO_REST_POSE(mario);
    }
    self->state = hero_a_anim_reset_mirror;
}
