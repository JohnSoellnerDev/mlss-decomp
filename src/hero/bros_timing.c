/* Bros move timing and cutscene steps: pair pose start and clear, the A/B press windows, and
 * the step ends that set each pose. */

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

/* Starts a bros move with hero_pair_place_then_a_clear. */
s32 pair_start_pose_then_place(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pair_place_then_a_clear);
    return 1;
}

/* Cutscene step: copies bit 0 of party flag sets 0 and 3 into world mode bits 6-7, then sends
   hero B to 20 px right and 16 px up of its target and hero A to 34 px left and 16 px down of its
   own, each with its pose action (SPRITE_MARIO_REST with no pose, else SPRITE_LUIGI_REST) and facing along its span.
   Hero B's state ends; the body goes on to hero_a_active_clear_anim. */
void hero_pair_place_then_a_clear(struct Actor *self)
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

    if (ACTOR_ACTIVE(mario))
    {
        HERO_REST_POSE(mario);
    }

    self->state = hero_a_active_clear_anim;
}

/* Idle step: once hero B is idle, hero A (if on the field) restarts its rate and progress and loses its
 * active flag, then hands the body to hero_a_active_anims_pair. */
void hero_a_step_16_b_idle_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0x10);
        }
        self->state = hero_a_active_anims_pair;
    }
}

/* Cutscene step: advances hero A's progress; once it is done, plays sound 0x88 (play_sound),
   starts action 0 on both heroes that are active (hero A art 0x202F, hero B art 0x205F, sprite
   mode 1) and goes on to hero_a_sprite_place_at_b. */
void hero_a_active_anims_pair(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x88, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, 0x202F, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x205F, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_sprite_place_at_b;
    }
}

/* Cutscene step: waits for hero A's sprite flag 8, then plays slot 0x2B, puts hero A 12 px above
   hero B's target (plus B's offsets) at height 0x2F with motion 0x466, gives it sprite action
   0x2030, clears its effect flag and press result, and goes on to hero_a_step_wait_press. */
void hero_a_sprite_place_at_b(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    u16 height;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, luigi->baseX / 0x100 + luigi->ofsX, luigi->baseY / 0x100 + luigi->ofsY,
                          luigi->baseZ / 0x100 + luigi->ofsZ - 12, -1);
            height = 0x2F;
            marioPart->body.arcHeight = height;
            set_motion_offsets(mario, 0x466);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xE, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        mario->work.press.hits = 0;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_step_wait_press;
    }
}

/* Hero A waits for the A button while stepping: frame values at the marks before the end of the
   step, pose 3 on a press inside the window, an effect at the end mark, flags and the sprite
   action at the full step, then the B sprite scale from the height difference. */
void hero_a_step_wait_press(struct Actor *self)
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
        self->state = hero_b_sprite_grow_a_place;
}

/* Grows hero B's sprite back to full size (0x10 a frame). Once it is full: if A's press.hits is 1, A goes
   on in hero_b_ready_a_place_anim; otherwise A takes jump frame 8, plays sound 0x2B and jumps in an
   arc onto this body's partner (the higher the partner's top, the higher the arc), and this body goes
   on in hero_a_step_end_82ec. */
void hero_b_sprite_grow_a_place(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 arcHeight;
    s32 x;
    s32 y;
    s32 z;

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
            mario->state = hero_b_ready_a_place_anim;
        return;
    }
    mario->sprite->flags.bits.hold = 0;
    mario->sprite->animSpeed = 8;
    mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        // Land on the target's target position (8.8 fixed point, rounded toward 0).
        x = target->baseX / 0x100 + target->ofsX;
        y = target->baseY / 0x100 + target->ofsY;
        z = target->baseZ / 0x100;
        z += target->ofsZ;
        place_targets(mario, x, y, z, -1);
        // The target's top: its own z offset if it is its object's main self, else its frame's.
        if (target == &target->part->body)
        {
            arcHeight = target->ofsZ;
        }
        else
        {
            find_frame_entry(target, 0);
            arcHeight = target->boxMaxZ;
        }
        arcHeight += target->baseZ / 0x100;
        arcHeight += DIV(0xE10, (arcHeight * arcHeight) / 0x40 + 0x3C);
        mario->arcHeight = arcHeight;
        set_motion_offsets(mario, 0x566);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_step_end_82ec;
}

/* Hero A's step end: moves hero A along its step, lights the frames of all three body chains as hero A
   nears the end of the step, lets the A key set the pose and hold the hero for the contact, and then
   resolves the contact with the partner inside the window [step_full, step_end]. Once the motion is
   done, the body goes on in hero_pair_finish_b_place_a_action. */
void hero_a_step_end_82ec(struct Actor *self)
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
            mario->statusArg.bits.value = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            mario->statusArg.bits.value = 0;
            mario->statusExtra = 0x100;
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
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 2, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    if (mario->flags.motion.done)
        self->state = hero_pair_finish_b_place_a_action;
}

/* Once hero A's sprite sets flag bit 3: hero B (if active) walks back to its data's target position
   (speed 0x300), with its move animation (SPRITE_MARIO_REST for slot -1, else SPRITE_LUIGI_REST), facing along its span,
   and goes on in enter_finish_rebuild. Sound 0x2B plays, and hero A (if active) jumps back to its
   data's target position in an arc 0x28 above its target height and starts action 4. */
void hero_pair_finish_b_place_a_action(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            // B's target position (8.8 fixed point, rounded toward 0).
            HERO_WALK_HOME(luigi, 0x300);
        }
        HERO_REST_AND_END(luigi);
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            data = mario->part;
            place_targets(mario, HOME_PX(data), -1);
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

/* Hero B (if active) goes on in hero_b_move_to_partner_pose. Sound 0x2B plays, and hero A (if active)
   jumps from where it is to its own target X/Y plus its offsets, at height 0, in an arc 0x32 above
   its target height, with action 3 (0x2030); this body goes on in hero_a_wait_reach_rate. */
void hero_b_ready_a_place_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    s32 x;

    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        luigi->state = hero_b_move_to_partner_pose;
    }
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(mario))
    {
        // A's own target position (8.8 fixed point, rounded toward 0) plus its offsets.
        x = mario->baseX / 0x100 + mario->ofsX;
        place_targets(mario, x, mario->baseY / 0x100 + mario->ofsY, 0, -1);
        // The arc peaks 0x32 above the target height.
        mario->arcHeight = mario->baseZ / 0x100 + 0x32;
        set_motion_offsets(mario, 0x800);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 3, 0x2030, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_a_wait_reach_rate;
}

/* Hero A's jump: steps A along its arc and waits for the frame it passes the arc's peak. Then
   sound 0x62 plays, A (if active) starts a new progress over 12 frames, and this body goes on in
   hero_a_active_place_partner_z. */
void hero_a_wait_reach_rate(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    s32 progress;

    step_motion(mario);
    if (arc_mark_reached(mario))
    {
        play_sound(0x62, -1); /* plays sound 0x62 */
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = DIV(PATH_END, 12);
            mario->progress = 0;
            mario->flags.bits.absTarget = 0;
        }
        self->state = hero_a_active_place_partner_z;
    }
}

/* Advances hero A's current motion. Once it is done: if A is active on the field, A jumps onto this
   body's partner (the partner's target X/Y plus its offsets, keeping A's own height, in pixels rounded
   toward 0) in an arc 0x28 high; then this body goes on in hero_a_step_reach_input. */
void hero_a_active_place_partner_z(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;
    s32 x;
    s32 z;
    u16 arcHeight;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            z = mario->posZ / 0x100;
            x = target->baseX / 0x100 + target->ofsX;
            place_targets(mario, x, target->baseY / 0x100 + target->ofsY, z, -1);
            arcHeight = 0x28;
            mario->arcHeight = arcHeight;
            set_motion_offsets(mario, 0x533);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_step_reach_input;
    }
}

/* Hero A's step with the A/B keys: the step ends at arcPeak * 0x4000 / arcSpeed, and near its end the pose
   is set from the keys: A makes hero A's contact (action 7, timing mode 3), B makes hero B's (action 1,
   timing mode 2). Hero B's frames and the partner's sprite follow the step. When the motion is done,
   hero A goes on in hero_a_active_place_partner_aux. */
void hero_a_step_reach_input(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 rate;
    s32 lead13;
    s32 lead10;
    s32 windowStart;
    s32 timingMode;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(mario);
    stepEnd = DIV(marioPart->body.ground << 14, marioPart->body.dhStep);
    rate = marioPart->body.motionStart;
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
            if (gWorld->mode.bits.advance != ADVANCE_NONE && (gSys.keys[1].pressed & 1) != 0)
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
            else if ((gSys.keys[1].pressed & 2) != 0)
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
            else if (mario->progress <= stepEnd && (gSys.keys[1].pressed & 3) != 0)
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
            enter_state(self, hero_b_ready_chain);
            return;
        }
        if (timingMode == TIMING_OTHER_BUTTON)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, hero_a_snap_to_b_target);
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
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0x10);
        }
        effect_spawn_at(0, POS_PX(mario), mario);
        self->state = hero_a_active_place_partner_aux;
    }
}

/* Advances hero A's current motion. Once it is done: if A is active on the field, A starts a
 * move onto this body's partner (its target plus its x/y/z offsets, in pixels rounded toward 0)
 * with aux speed 0xC0; then this body goes on in hero_a_timing_window_9804. */
void hero_a_active_place_partner_aux(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;
    s32 x;
    s32 y;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            place_targets(mario, x, y, target->baseZ / 0x100 + target->ofsZ, -1);
            set_motion_speed_aux(mario, 0, 0xC0);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_timing_window_9804;
    }
}

/* Hero A timing window: the window is set by the hero's rate; the A key inside it sets
   the pose and the timer, a reached step ends it. A timer mode in the window resolves the
   contact with the partner (a hard hit for mode above 1, a soft one otherwise), spawns
   its effect and sets the flag; a reached step plays the last animation. */
void hero_a_timing_window_9804(struct Actor *self)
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
            mario->statusArg.bits.value = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            mario->statusArg.bits.value = 0;
            mario->statusExtra = 0x100;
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
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 4, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    if (mario->flags.motion.done)
        self->state = hero_pair_finish_b_place_a_action_copy;
}

/* Waits for hero A's animation to end, then sends hero B back to its home target, puts it in its
   idle pose facing along its span and hands it over to the finish-rebuild state; plays sound 0x2B
   and sends hero A home in an arc 0x28 above its target, then starts A's action 4. */
void hero_pair_finish_b_place_a_action_copy(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            // Home position, 8.8 fixed point rounded toward 0.
            HERO_WALK_HOME(luigi, 0x300);
        }
        HERO_REST_AND_END(luigi);
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            data = mario->part;
            place_targets(mario, HOME_PX(data), -1);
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

/* Sends hero B (if active) to the body's partner: to the partner's target plus its x/y offsets, at
   motion speed 0x200, and puts B in its idle pose (0x2002, or 0x204F when it has a pose index)
   facing along its span. Then waits in hero_b_progress_end. */
void hero_b_move_to_partner_pose(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;

    if (ACTOR_ACTIVE(luigi))
    {
        // Partner's target, 8.8 fixed point rounded toward 0, plus its offset.
        x = target->baseX / 0x100 + target->ofsX;
        place_targets(luigi, x, target->baseY / 0x100 + target->ofsY, 0, -1);
        set_motion_start(luigi, 0x200);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        HERO_REST_POSE(luigi);
    }
    self->state = hero_b_progress_end;
}
