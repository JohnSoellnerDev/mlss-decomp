/* Hero A walking toward its partner, then pairing with it, with the active copy and place-on-
 * partner states. */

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

/* Moves hero A along its motion with hero B carried 0x1E pixels below it. When A arrives: plays
 * sound 0x8E, puts B at A's position, plays action 5 on A and action 3 on B (each if active),
 * spawns effect 0x2F90 0x17 above A and continues with hero_a_active_place_partner_anims. */
void hero_a_active_copy_pos_fx(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ - (0x1E << 8);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x8E, -1);
        luigi->posX = mario->posX;
        luigi->posY = mario->posY;
        luigi->posZ = mario->posZ;
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 5, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 3, 0x205F, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0x2F90, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100 + 0x17, mario);
        self->state = hero_a_active_place_partner_anims;
    }
}

/* Once hero A's sprite animation has finished, sends hero A (if active) to the partner's target plus the
 * partner's offset, plays action 6 on hero A and action 4 on hero B (each if active), clears the top 4 bits
 * of hero A's timer and continues with hero_a_walk_to_partner_then_pair. */
void hero_a_active_place_partner_anims(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;
    s32 y;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            place_targets(mario, x, y, target->baseZ / 0x100 + target->ofsZ, -1);
            set_motion_speed_aux(mario, 0, 0xC0);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 6, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 4, 0x205F, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_walk_to_partner_then_pair;
    }
}

/* Hero A walks toward its partner, then pairs with it. Each frame it steps A (with flag bit 6 of the
 * world set while it moves), draws both heroes, and watches the key: a press in the window sets A's
 * timer phase (1 = reached the end, 2 = key pressed). A phase above 0 makes A touch its partner
 * through a contact action (effect 0x2E47 or 0x70B) and restarts the walk. B follows A's position. At
 * the full step A gets its end pose (action 7, B action 5) and hands the body on to
 * hero_pair_place_action_both once its motion is done. */
void hero_a_walk_to_partner_then_pair(struct Actor *self)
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
            mario->statusArg.bits.value = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_JUMP | HIT_REACHES |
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
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 5, 0x205F, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    if (mario->flags.motion.done)
        self->state = hero_pair_place_action_both;
}

/* Waits for hero A's animation to end, then sends hero B home in an arc 0x28 above its home target
   and starts B's action 4; plays sound 0x2B and does the same for hero A. */
void hero_pair_place_action_both(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            // Home position, 8.8 fixed point rounded toward 0.
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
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

/*
 * State: once hero B's animation ends, sends B to hero A's target plus A's offsets
 * (0x1E px lower, arc 0x14 above A's target, speed 0x800), starts B's action 5
 * (art SPRITE_MARIO, or SPRITE_LUIGI when B has a pose) and moves on to hero_b_active_start_step.
 */
void hero_b_active_place_at_a_pose(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 x;
    s32 y;
    s32 z;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            // A's target, 8.8 fixed point rounded toward 0, plus A's offsets.
            x = mario->baseX / 0x100 + mario->ofsX;
            y = mario->baseY / 0x100 + mario->ofsY;
            z = mario->baseZ / 0x100 - 0x1E;
            place_targets(luigi, x, y, z, -1);
            luigi->arcHeight = mario->baseZ / 0x100 + 0x14;
            set_motion_offsets(luigi, 0x800);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_active_start_step;
    }
}

/*
 * State: moves hero B until it lands at hero A, then plays effect 0x2F7D at A and sound 0x54, restarts B's
 * progress over 20 frames, starts B's action 2 (art 0x205F) and replays A's current animation (anim) with A's
 * art and the next palette, then moves on to hero_b_active_hand_over.
 */
void hero_b_active_start_step(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *spriteA;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2F7D, POS_PX(mario), mario);
        play_sound(0x54, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 20);
        }
        spriteA = mario->sprite;
        sprite_set_action(luigi, 2, 0x205F, spriteA->frame);
        // A's art (spriteId) with the low nibble of vy plus one in bits 12-15.
        sprite_set_action(mario, spriteA->anim, SPRITE_ID(spriteA), spriteA->frame);
        self->state = hero_b_active_hand_over;
    }
}

/*
 * State: sets world mode bits 6-7 and moves hero A toward its target (held back by
 * rate * frame / 128 when hero B's target lies left of A's). Once A crosses B's target X,
 * snaps A onto B's target, starts A's action 8 (art 0x2030), restarts A's progress over
 * 8 frames and moves on to hero_a_active_follow_b.
 */
void hero_a_snap_to_b_target(struct Actor *self)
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
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 8, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 8);
        }
        self->state = hero_a_active_follow_b;
    }
}

/*
 * State: advances hero A's motion; once it arrives, sends A to hero B's target
 * plus B's offsets (8 px lower, arc 0x20 above A's new target, speed 0x300),
 * starts B's action 6 (art 0x205F) and moves on to hero_pair_follow_step.
 */
void hero_a_active_follow_b(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 x;
    s32 y;
    s32 z;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            // B's target, 8.8 fixed point rounded toward 0, plus B's offsets.
            x = luigi->baseX / 0x100 + luigi->ofsX;
            y = luigi->baseY / 0x100 + luigi->ofsY;
            z = luigi->baseZ / 0x100 + luigi->ofsZ;
            place_targets(mario, x, y, z - 8, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x300);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 6, 0x205F, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_pair_follow_step;
    }
}

/* Hero A follows the partner: hero B's sprite scale from hero A's height, frame and layer values
   at the marks of the step, hero B's pose on the keys, then hero A is placed on the partner. */
void hero_pair_follow_step(struct Actor *self)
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
    s32 height;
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
        enter_state(self, hero_a_on_partner);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x30, -1);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, target->baseX / 0x100 + target->ofsX - 8, target->baseY / 0x100 + target->ofsY,
                      target->baseZ / 0x100 + target->ofsZ - 8, -1);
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
        height += DIV(0x1000, height * height / 0x40 + 0x40);
        mario->arcHeight = height;
        set_motion_offsets(mario, 0x600);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 0xC, SPRITE_MARIO, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 7, 0x205F, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_link_to_partner_fx;
}

/* Steps hero A's motion while hero B's sprite grows back to full size (0x10 a frame); once A's motion is
   done, sets both heroes' poses and resolves A's contact with this body's partner. If that hands A over
   (result 1) A's slot is updated and this state ends; otherwise an effect plays on the partner when it
   needs one, A gets its next rate and the sequence goes on in hero_a_active_set_targets. */
void hero_a_link_to_partner_fx(struct Actor *self)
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
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xC, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, HERO_STAND, SPRITE_LUIGI, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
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

            x = (target->baseX / 0x100) + target->ofsX;
            y = (target->baseY / 0x100) + target->ofsY;
            z = (target->baseZ / 0x100) + target->ofsZ;
            effect_spawn_at(0x70B, x, y, z, target);
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 8);
        }
        self->state = hero_a_active_set_targets;
    }
}

/* Steps hero A's progress; once it is done, plays sound slot 0x30 and, while A is active on the field,
   sends A to 0x3C pixels left of its own target point, 0x28 above its target height, with motion
   offsets 0x500, and puts it in pose 0xB (animation 0x2000). The sequence goes on in
   hero_a_active_fx_mirror. */
void hero_a_active_set_targets(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x30, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, (mario->baseX / 0x100) + mario->ofsX - 0x3C,
                          (mario->baseY / 0x100) + mario->ofsY, 0, -1);
            mario->arcHeight = (mario->baseZ / 0x100) + 0x28;
            set_motion_offsets(mario, 0x500);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xB, SPRITE_MARIO, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_active_fx_mirror;
    }
}

/* Steps hero A's motion; once it is done, plays sound slot 0x2E and effect 0x1E at A, puts A (while it
   is active on the field) in pose 8 (animation 0x2034), mirrors A's sprite and goes on in
   hero_pair_place_finish_sprite. */
void hero_a_active_fx_mirror(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 8, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        mario->sprite->oam.bits.flipX = 1;
        self->state = hero_pair_place_finish_sprite;
    }
}

/* Waits for hero A's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_place_finish_sprite(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        HERO_REST_AND_END(luigi);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Starts hero A's jump onto this body's partner: plays sound 0x62 and effect 0x2F9E at A, sends A
   in an arc to just above the partner's top (the higher the target, the higher the arc), and puts A
   in its jump pose and B in its watching pose. Goes on in hero_a_active_step_12. */
void hero_a_on_partner(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 arcHeight;

    play_sound(0x62, -1);
    effect_spawn_at(0x2F9E, POS_PX(mario), mario);
    if (ACTOR_ACTIVE(&marioPart->body))
    {
        place_targets(mario, (target->baseX / 0x100) + target->ofsX, (target->baseY / 0x100) + target->ofsY,
                      (target->baseZ / 0x100) + target->ofsZ + 0x3C, -1);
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
        arcHeight += DIV(0x1000, (arcHeight * arcHeight) / 0x40 + 0x40);
        mario->arcHeight = arcHeight;
        set_motion_offsets(mario, 0x600);
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 9, 0x2030, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 7, 0x205F, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_active_step_12;
}

/* Steps hero A's jump arc onto the partner (started by hero_a_on_partner) while hero B's sprite grows back to
   full size (0x10 a frame). Once A lands, puts it in its landing pose, starts its next progress at rate
   0x4000 / 12 and goes on in hero_a_active_follow_b_aux. */
void hero_a_active_step_12(struct Actor *self)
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
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 3, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0xC);
        }
        self->state = hero_a_active_follow_b_aux;
    }
}

/* Once hero A's progress is done (12 frames, started by hero_a_active_step_12), A (if active) moves
   from rest, speeding up by 0xCC a frame, to 4 px below this body's partner's target position plus
   its offsets, and this body goes on in hero_a_step_threshold_c16c. */
void hero_a_active_follow_b_aux(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, (target->baseX / 0x100) + target->ofsX,
                          (target->baseY / 0x100) + target->ofsY, (target->baseZ / 0x100) + target->ofsZ - 4,
                          -1);
            set_motion_speed_aux(mario, 0, 0xCC); /* start speed 0, acceleration 0xCC */
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_step_threshold_c16c;
    }
}

/* Reset the contact bits and scale, then start the contact action on the partner. */
static inline s32 link_partner(struct Actor *a, struct Actor *partner, u32 hit)
{
    a->statusArg.bits.value = 0;
    a->statusExtra = 0x100;
    return resolve_contact_action(a, partner, 0, 0, hit);
}

/* Hero A step marks: frame values before the end of the step, a pose on the A key in the window,
   timer mode 1/2 at the end or on A/B, then the contact action with the partner and the next state. */
void hero_a_step_threshold_c16c(struct Actor *self)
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
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 0xB, 0x2030, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, HERO_STAND, SPRITE_LUIGI, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_a_sprite_set_targets;
}

/* State: once hero A's animation ends, plays sound 0x2B (play_sound queues a song) and, while A
   is on the field, starts an arcing jump to 60 pixels left of where it stands plus its own offset
   (ofsX, ofsY), at height 0, peaking 40 pixels above its current height (speed 0x500), with
   action 0xA (art 0x2030) in sprite mode 0. The jump goes on in hero_a_step_stage_fx. */
void hero_a_sprite_set_targets(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, (mario->baseX / 0x100) + mario->ofsX - 60,
                          (mario->baseY / 0x100) + mario->ofsY, 0, -1);
            mario->arcHeight = (mario->baseZ / 0x100) + 40; /* the arc's peak */
            set_motion_offsets(mario, 0x500);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xA, 0x2030, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_step_stage_fx;
    }
}

/* One frame of hero A's arcing move that hero_a_sprite_set_targets starts: moves the hero, switches its
 * sprite to action 9 a third of the way and to action 3 two thirds of the way, and once it has arrived clears
 * slot 0x2E, spawns effect 0x1E at the hero, sets action 8 and hands over to
 * active_targets_hero_pair_place_finish_b. The sprite actions only apply while the hero's mode is 2 or 4
 * (bits 1-2). */
void hero_a_step_stage_fx(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    step_motion(mario);
    /* a third of 0x4000 */
    if (step_reached(mario, 0x1555) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 9, 0x2030, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    /* two thirds */
    if (step_reached(mario, 0x2AAA) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 3, 0x2030, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 8, 0x2034, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = active_targets_hero_pair_place_finish_b;
    }
}

/*
 * Once hero A's animation has finished (sound 0x53), sends hero B and then hero A back to
 * their home positions (data->target) at speed 0x400, each in its standing pose (SPRITE_MARIO_REST, or
 * SPRITE_LUIGI_REST when it has a pose index) facing the way its span says, and leaves both waiting in
 * enter_finish_rebuild for the walk to end.
 */
void active_targets_hero_pair_place_finish_b(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (mario->sprite->flags.bits.animDone)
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

/* Advances hero B's motion. When that motion has finished, hero A is handed over to hero_a_active_copy_pos_fx
 * if it is drawn (active), and hero B's state is cleared. */
void hero_b_active_hand_over(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
            mario->state = hero_a_active_copy_pos_fx;
        luigi->state = NULL;
    }
}

/* Ready step of hero A's chain: when hero B is in a pose-animation mode (mode bits 1-2 are 1 or 2,
   i.e. mode & 6 is 2 or 4), B switches to hero_b_pose_anim; then this body goes to its no-op state. */
void hero_b_ready_chain(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (ACTOR_ACTIVE(&luigiPart->body))
        luigi->state = hero_b_pose_anim;
    self->state = noop_state_080acec0;
}

/* Steps hero B's body. Once its progress passes 0x1FFF, plays sound 0x53; when
 * the body is in mode 2 or 4, switches its sprite to action 1 (0x205F) and sets
 * the sprite's flag bit 4, then returns the body to state 0. */
void hero_b_progress_end(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    step_motion(luigi);
    if (luigiPart->body.progress > 0x1FFF)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 1, 0x205F, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        luigi->sprite->flags.bits.hold = 1;
        luigi->state = NULL;
    }
}

/* Hero A's step: once its body has flag 0x20 set, a body in an active state (mode & 6 is 2 or 4)
 * drops back to action 0 with no mirror and mode 0, then the caller moves to hero_a_step_16_b_idle_alt. */
void hero_a_active_clear_anim(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_step_16_b_idle_alt;
    }
}

/* Hero B is drawn in its pose: restart its pose animation (image SPRITE_MARIO, or SPRITE_LUIGI when it has
 * a pose index), set the sprite's mode to 1, and hand hero A's body over to place-at-pose. */
void hero_b_pose_anim(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        HERO_SET_ACTION(luigi, HERO_WIND_UP);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_b_active_place_at_a_pose;
}

/* Empty hero state: does nothing. */
void noop_state_080acec0(struct Actor *self)
{
}

/* Starts a bros move with hero_b_on_object. */
u32 pair_start_pose(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_b_on_object);
    return 1;
}

/*
 * Hero state: the heroes reached the tracked object. Copies two party flags
 * (bit 13 and bit 31 of the party word at +8) into the top two bits of the
 * world's mode byte and clears slot 0x53. Each hero whose mode is 2 or 4 is
 * sent to a spot below the tracked object (hero B at +0x50, hero A at +0x28
 * in X, both +0x6E in Y), plays action SPRITE_MARIO_REST (no pose) or SPRITE_LUIGI_REST and faces
 * along its span; hero B then drops its state and rebuilds. This body then
 * waits in hero_a_stop_anim.
 */
void hero_b_on_object(struct Actor *self)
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
    if (ACTOR_ACTIVE(mario))
    {
        HERO_REST_POSE(mario);
    }
    self->state = hero_a_stop_anim;
}
