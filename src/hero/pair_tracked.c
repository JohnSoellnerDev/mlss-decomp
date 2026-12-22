/* Cutscene-style tracked pair: both heroes are placed at the focus object and hero B's child
 * chain is linked. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "actor/owner_moves.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_tracked.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/hero_inline.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "hero/object_states.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Starts a bros move with hero_pair_place_both_tracked. */
u32 hero_pair_start_with_pose(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pair_place_both_tracked);
    return 1;
}

/*
 * Cutscene step: copies bit 0 of party flags 0x47 and 0x49 into world mode
 * bits 6-7, then sends hero A to (+0x40, +0x6E) and hero B to (+0x1E, +0x6E)
 * from the focus object's last position (speed 0x200), each with its walk
 * action (SPRITE_MARIO_REST with no pose, else SPRITE_LUIGI_REST) and facing along its span.
 * Hero A's state ends and it rebuilds; the body goes on to hero_b_end_a.
 * Each hero is only touched while its mode is 2 or 4.
 */
void hero_pair_place_both_tracked(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    gWorld->brosMove = 7;
    /* gWorld mode bits 6-7 from bit 0 of Luigi's flag sets 4 and 7 */
    gWorld->mode.bits.advance = (gParty->bros[1].hintHand & 1) + (gParty->bros[1].advancedHand & 1) * 2;
    play_sound(0x53, -1);

    /* hero A */
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, obj_last_x(focus_obj()) + 0x40, obj_last_y(focus_obj()) + 0x6E, 0, -1);
        set_motion_start(mario, 0x200);
    }
    HERO_REST_AND_END(mario);

    /* hero B */
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, obj_last_x(focus_obj()) + 0x1E, obj_last_y(focus_obj()) + 0x6E, 0, -1);
        set_motion_start(luigi, 0x200);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        HERO_REST_POSE(luigi);
    }
    self->state = hero_b_end_a;
}

/* Step 16 of hero B, once hero A is free: if B is in one of its two walking modes (mode & 6 of 2 or 4)
   it restarts B's move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; this body then
   moves on to hero_b_spawn_child_chain. */
void hero_b_step16_when_a_free(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (marioPart->body.state == NULL)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 0x10);
        }
        self->state = hero_b_spawn_child_chain;
    }
}

/*
 * Cutscene step: waits until hero B's motion is done (flags bit 5, set by
 * state_stack_advance_progress), then sets slot 0x87, gives hero B action
 * 0x2055 and spawns two linked objects next to it: object 0x208B at
 * (+18 px, +14 px Z) drawn 3 below hero B, and a child of that with action
 * 0x20B9 another 16 px up in Z, drawn 2 above hero B. Hero B then starts a
 * new 120-frame motion and the body goes on to hero_b_step_window_d3c38.
 * Hero B is only touched while its mode is 2 or 4.
 */
void hero_b_spawn_child_chain(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *spawned;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x87, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0x2055, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        /* first object: beside hero B, drawn just behind it (positions are 8.8 fixed point) */
        spawned = obj_spawn_linked(luigi, 0x208B, NULL);
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth - 3;
        spawned->flags.bits.noShadow = 1;
        spawned->posX += 0x1200;
        spawned->posZ += 0xE00;
        /* second object, linked to the first: drawn just in front of hero B */
        spawned = obj_spawn_linked(spawned, 0, NULL);
        sprite_set_action(spawned, 0, 0x20B9, 0);
        spawned->posZ += 0x1000;
        spawned->sprite->flags.bits.mode = ANIM_LOOP;
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth + 2;
        spawned->flags.bits.noShadow = 1;

        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0x78);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_window_d3c38;
    }
}

/* Hero B steps through the window: frame and layer values when the progress passes the first mark,
   a body part and pose on the B key, the timer mode at the end of the step, then the child sprite,
   the release of the child chain and the walk back to hero A. */
void hero_b_step_window_d3c38(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepMark;
    s32 stepEnd;
    s32 rate;
    s32 leadStep;
    s32 windowLo;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepMark = PATH_END;
    stepEnd = PATH_END;
    state_stack_advance_progress(luigi);
    rate = luigi->motionStart;
    leadStep = stepMark - rate * 30;
    stepMark -= ((((rate << 1) + rate) << 2) + rate) << 1;
    windowLo = stepMark;

    if (luigi->progress < stepEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        if (step_reached(luigi, leadStep))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(luigi, stepMark, stepEnd))
        {
            set_body_part(luigi, 2, 0, -0x28, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                body_set_pose(3, luigi, 0, -0x3C);
                obj_free_parts(luigi);
                press_mark_b_done();
                if (!press_a_open())
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(luigi, TIMING_HIT);
            }
        }

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, stepEnd))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(luigi);
            }
            else if (luigi->progress <= stepEnd && (gSys.keys[1].pressed & 3) != 0)
            {
                press_mark_b_done();
                if (!press_a_open())
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                    body_set_pose(6, luigi, 0, -0x3C);
                }
            }
        }
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, windowLo, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_child_align_finish);
        return;
    }

    if (step_reached(luigi, stepMark))
    {
        play_sound(0x156, -1);
        if (ACTOR_ACTIVE(luigi->child))
        {
            sprite_set_action(luigi->child, 1, 0x208B, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }

    if (TIMING_RESULT(luigi) == TIMING_MISSED)
        luigi->flags.bits.absTarget = 1;

    if (!luigi->flags.motion.done)
        return;

    obj_release(luigi->child->child);
    obj_release(luigi->child);
    play_sound(0x9B, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 3, 0x2055, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, mario->baseX / 0x100 + mario->ofsX - 0x14, mario->baseY / 0x100 + mario->ofsY, 0,
                      -1);
        set_motion_start(luigi, 0x200);
    }
    self->state = hero_pair_anim_place_b_at_partner;
}

/* Hero pair state: steps hero B's motion and, once it has finished, gives hero A action 0x2037 and hero B
 * action 0x2055, sends hero B (speed 0x200) to 10 pixels left of the partner's target position plus its
 * offset, and moves on to hero_b_link_partner_step16. */
void hero_pair_anim_place_b_at_partner(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, 0x2037, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 4, 0x2055, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            /* target's target position is 8.8 fixed point */
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 10,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            set_motion_start(luigi, 0x200);
        }
        self->state = hero_b_link_partner_step16;
    }
}

/*
 * Hero pair state: steps hero B's motion and moves hero A along by the same amount. Once B's motion has
 * finished it clears slot 0x63, resets B's scale, resolves the hit on the partner, spawns effect 0x6C4 at the
 * partner when it still has HP (or flag 2), restarts B's progress at rate 0x4000 / 16 (mode 2 or 4 only) and
 * moves on to hero_pair_place_both_finish_adv.
 */
void hero_b_link_partner_step16(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;
    struct ActorPart *data;
    s32 x;
    s32 y;

    step_motion(luigi);
    mario->posX += luigi->posX - luigi->baseX;
    mario->posY += luigi->posY - luigi->baseY;
    mario->posZ += luigi->posZ - luigi->baseZ;
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x63, -1);
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_POPUP_ON_GROUND);
        luigi->count++;
        data = target->part;
        if (data->hp > 0 || data->battleFlags.bits.staysUp)
        {
            /* target's target position, 8.8 fixed point, plus its offset */
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6C4, x, y, 0, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0x10);
        }
        self->state = hero_pair_place_both_finish_adv;
    }
}

/*
 * Hero pair state: steps hero B's motion and, once it has finished, clears slot 0x53 and, for hero A and then
 * hero B (each only in mode 2 or 4), sends the hero to its data's target position (8.8 fixed point, speed
 * 0x400), sets the standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces it
 * along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void hero_pair_place_both_finish_adv(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x53, -1);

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

/* Last step of hero B's child alignment: releases the child's own child, copies hero B's position onto its
   child, switches hero B to action 1 (0x2066) when its mode is 2 or 4, switches the child to action 1 (0x2095)
   if it has one, and moves on to hero_b_place_at_a_height. */
void hero_b_child_align_finish(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    obj_release(luigi->child->child);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        sprite_set_action(luigi, 1, 0x2066, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 1, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_b_place_at_a_height;
}

/* Body state: once hero B's sprite animation is done, switch B (and the object it carries) to the next action
 * and send B onto hero A: aim at A's position (12 below its offset Z) with a jump as high as the top of A's
 * frame, then go on with hero_b_step_keys_d4a18. */
void hero_b_place_at_a_height(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    s32 x;
    s32 y;
    s32 z;
    s32 height;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 2, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 2, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            /* A's position in pixels (24.8 fixed point, rounded towards 0) */
            x = mario->baseX / 0x100 + mario->ofsX;
            y = mario->baseY / 0x100 + mario->ofsY;
            z = mario->baseZ / 0x100;
            z += mario->ofsZ;
            place_targets(luigi, x, y, z - 12, -1);
            if (mario == &mario->part->body)
                height = mario->ofsZ;
            else
            {
                find_frame_entry(mario, 0);
                height = mario->boxMaxZ;
            }
            height += mario->baseZ / 0x100;
            height = height + DIV(0x400, (height * height) / 64 + 0x20);
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x400);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_keys_d4a18;
    }
}

/* Per frame while hero B is in its key-driven phase: steps B, moves its child body along with it, and
 * when world mode bits 6-7 are set, watches two step marks 26 steps before B's end. At the first mark it
 * draws the frames and, for the matching mode (0x80 or 0x40), places hero A's body part. The A key (or
 * the B key pair) sets a pose on hero A and flags B's timer; reaching the end moves B on to
 * hero_b_window_d5114. The top 4 bits of body->timer hold the phase; a phase above 1 hands over to
 * hero_a_mode_place_finish. */
void hero_b_step_keys_d4a18(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 end;
    s32 rate;
    s32 leadPart;
    s32 lead;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    step_motion(luigi);
    child = luigi->child;
    child->posX = luigi->posX;
    child->posY = luigi->posY;
    child->posZ = luigi->posZ;

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        rate = luigi->motionStart;
        /* both marks lie 26 steps before the end of the step */
        lead = PATH_END + rate * -26;
        leadPart = PATH_END + rate * -26;
        end -= rate * 14;

        if (luigi->progress < end)
        {
            luigi->flags.bits.absTarget = 0;
        }

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (gWorld->mode.bits.advance != ADVANCE_NONE && step_reached(luigi, lead))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_30(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                sprite_objects_draw_obj_tiles(0x4C, 0xC);
            }

            if (step_in_window(luigi, leadPart, end))
            {
                if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
                    set_body_part(mario, 1, -22, 0, 0);
                else if (gWorld->mode.bits.advance == ADVANCE_HINT)
                    set_body_part(mario, 0xFF000000, -22, 0, 0);
                if ((gSys.keys[1].pressed & 1) != 0)
                {
                    body_set_pose(7, mario, 8, -0x28);
                    obj_free_parts(mario);
                    press_mark_a_done();
                    if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                    {
                        body_speed_reset(mario, luigi, target);
                        display_flush();
                    }
                    SET_TIMING_RESULT(luigi, TIMING_HIT);
                }
            }

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                if (step_reached(luigi, end))
                {
                    press_mark_a_done();
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(mario);
                }
                else if (luigi->progress <= end)
                {
                    if ((gSys.keys[1].pressed & 1) != 0 || (gSys.keys[1].pressed & 3) != 0)
                    {
                        press_mark_a_done();
                        if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                        {
                            SET_TIMING_RESULT(luigi, TIMING_MISSED);
                            body_speed_reset(mario, luigi, target);
                            display_flush();
                            obj_free_parts(mario);
                            body_set_pose(6, mario, 8, -0x28);
                        }
                    }
                }
            }
        }
        timerMode = TIMING_RESULT(luigi);
        if (timerMode != TIMING_PENDING && step_in_window(luigi, lead, end) && timerMode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, hero_a_mode_place_finish);
            return;
        }

        if (!step_reached(luigi, end))
            return;
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = hero_b_window_d5114;
}

/* Hero B moves in its window: its child follows its position and the step's progress advances. The B
   key sets the top nibble of its timer (a pending command, low 12 bits kept), and a pending command
   above 1 hands over to hero_b_fx_place_tracked. While hero B is below hero A's height its sprite scale
   follows the height gap. Once its step flag (0x20) is set, the sprites take their actions, hero B is
   placed at the partner's target, and it moves on to hero_b_link_partner_after_a. */
void hero_b_window_d5114(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 stepEnd;
    s32 rate;
    s32 leadStep;
    s32 windowLo;
    s32 windowMid;
    s32 height;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    step_motion(luigi);
    child = luigi->child;
    child->posX = luigi->posX;
    child->posY = luigi->posY;
    child->posZ = luigi->posZ;
    rate = luigi->motionStart;
    leadStep = stepEnd - (rate << 3);
    windowLo = stepEnd - (rate << 2);
    windowMid = stepEnd - (rate << 2);
    stepEnd += rate << 3;

    if (luigi->progress < stepEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, leadStep, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, windowLo, stepEnd, luigi, B_BUTTON, 0x18, 0, 1, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepEnd, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, windowMid, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_fx_place_tracked);
        return;
    }

    if (luigi->posZ < luigi->baseZ && luigi->posZ < mario->posZ + (mario->ofsZ << 8))
    {
        if (mario->sprite->scaleY == 0x100)
        {
            if (ACTOR_ACTIVE(luigi))
            {
                sprite_set_action(luigi, 3, 0x2066, 0);
                luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            if (luigi->child != NULL)
            {
                sprite_set_action(luigi->child, 3, 0x2095, 0);
                luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
            }
            if (ACTOR_ACTIVE(mario))
            {
                sprite_set_action(mario, 0, 0x2037, 0);
                mario->sprite->flags.bits.mode = ANIM_LOOP;
            }
        }
        mario->sprite->scaleY = DIV(luigi->posZ, mario->posZ / 0x100 + mario->ofsZ);
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 4, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 4, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 0x10,
                          target->baseY / 0x100 + target->ofsY, target->baseZ / 0x100 + target->ofsZ, -1);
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
            height += DIV(0x400, height * height / 0x40 + 0x20);
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x500);
        }
        self->state = hero_b_link_partner_after_a;
    }
}

// Moves hero B (carrying its child object along) while hero A's sprite grows back to full size;
// once A is full size it returns to its idle action. When B's motion ends, B drops the child,
// plays sound 0x55 and hits the partner (effect 0x6C4 on it if it shows damage), then B and the
// child take action 5 and the owner goes on to hero_b_place_at_target_h.
void hero_b_link_partner_after_a(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    // Grow A's sprite by 1/16 per frame up to 0x100 (full size).
    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY > 0xFF)
        {
            mario->sprite->scaleY = 0x100;
            if (ACTOR_ACTIVE(mario))
            {
                sprite_set_action(mario, 0, -1, 0);
                mario->sprite->oam.bits.flipX = 0;
                mario->sprite->flags.bits.mode = ANIM_LOOP;
            }
        }
    }
    // Flag 0x20: B's motion has ended.
    if (luigi->flags.motion.done)
    {
        obj_release(luigi->child);
        play_sound(0x55, -1);
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_REACHES | HIT_LOWERS_DEF | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 effectX = target->baseX / 0x100 + target->ofsX;
            s32 effectY = target->baseY / 0x100 + target->ofsY;

            effect_spawn_at(0x6C4, effectX, effectY, 0, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 5, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 5, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_place_at_target_h;
    }
}

/* Once hero B's animation has finished: plays sound 0x2B, gives hero B action 6 and its child
   action 6, sends B to 24 px left of its target, 12 px up, sets a ~22-frame progress rate and
   moves on to hero_pair_place_both_finish_step. */
void hero_b_place_at_target_h(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 6, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 6, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 0x18,
                          luigi->baseY / 0x100 + luigi->ofsY, 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0xC;
            set_motion_offsets(luigi, 0x400);
        }
        luigi->motionStart = 0x2E8; /* 0x4000 / 22 */
        self->state = hero_pair_place_both_finish_step;
    }
}

/* Steps hero B's motion. When it ends: plays sound slot 0x53, and each hero in turn (A, then B)
   walks back to its home spot (its data's target, in 1/256 pixels), takes its idle action facing
   along its span, and clears its state to enter the finish rebuild. */
void hero_pair_place_both_finish_step(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    step_motion(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/*
 * Spawns effect 0x2F7D at the owner, puts hero B (if active) and its child into action 4, sends an active
 * hero B to (0xA0, 0x73, 0x55) from the object the camera follows (gWorld->tracked) with height 0x5C and
 * motion offsets 0x433, and goes on to hero_pair_b_window_5f5c.
 */
void hero_b_fx_place_tracked(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    u16 height;

    effect_spawn_at(0x2F7D, POS_PX(self), self);
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        sprite_set_action(luigi, 4, 0x2066, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 4, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, obj_last_x(tracked_obj()) + 0xA0, obj_last_y(tracked_obj()) + 0x73, 0x55, -1);
        height = 0x5C;
        luigi->arcHeight = height;
        set_motion_offsets(luigi, 0x433);
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = hero_pair_b_window_5f5c;
}

/*
 * Hero B's pair window: each frame it steps hero B and its child, grows hero A's sprite
 * to full scale, and while the window is open (progress between lead6 and end) waits for
 * the A/B keys (gSys.keys bits 1-2). A key press plays the pair frames and sets the
 * timer's high nibble; once the window passes it moves to hero_b_remove_child_fx or to
 * hero_b_link_ready_objs (when progress is done).
 */
void hero_pair_b_window_5f5c(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 rate;
    s32 leadFar;
    s32 nearEdge;
    s32 leadNear;
    s32 end;
    s32 tmode;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY > 0xFF)
        {
            mario->sprite->scaleY = 0x100;
            if (ACTOR_ACTIVE(&marioPart->body))
            {
                sprite_set_action(mario, 0, -1, 0);
                mario->sprite->oam.bits.flipX = 0;
                mario->sprite->flags.bits.mode = ANIM_LOOP;
            }
        }
    }

    rate = luigi->motionStart;
    leadFar = -(rate * 9) + 0x4000;
    leadNear = PATH_END - rate * 6;
    nearEdge = leadNear;
    end = rate * 10 + PATH_END;
    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, leadFar, 50, mario, luigi, target);
        PRESS_WINDOW(luigi, nearEdge, end, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);
    if (tmode != TIMING_PENDING && step_in_window(luigi, leadNear, end) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_remove_child_fx);
        return;
    }

    if (step_reached(luigi, nearEdge))
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 7, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 7, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x11F, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 10, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 10, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX, luigi->baseY / 0x100 + luigi->ofsY, 0,
                          -1);
            set_motion_speed_aux(luigi, 0, 0x100);
        }
        self->state = hero_b_link_ready_objs;
    }
}

/*
 * State: hero B moves and carries its child object along. When the move is done the child is
 * released, both take pose 0xB, every active target in the object list that isn't excluded
 * (untargetable) is hit (with effect 0x6D4 where it shows one), and B starts a 32-step motion
 * for hero_pair_place_both_finish_adv_alt.
 */
void hero_b_link_ready_objs(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 i;

    step_motion_scaled(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (luigi->flags.motion.done)
    {
        play_sound(0x9B, -1);
        obj_release(luigi->child);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xB, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 0xB, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        for (i = 0; i < 6; i++)
        {
            struct Actor *targetBody = &gWorld->slots[i]->body;

            if (targetBody->mode.bits.side == SIDE_ENEMY && !targetBody->part->attackFlags.bits.untargetable)
            {
                luigi->statusArg.bits.value = 0x1E;
                luigi->statusExtra = 0xCC;
                resolve_contact_action(luigi, targetBody, 0, 0,
                                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_THUNDER |
                                           HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                if (targetBody->part->hp > 0 || targetBody->part->battleFlags.bits.staysUp)
                {
                    s32 fxX = targetBody->baseX / 0x100 + targetBody->ofsX;
                    s32 fxY = targetBody->baseY / 0x100 + targetBody->ofsY;

                    effect_spawn_at(0x6D4, fxX, fxY, 0, targetBody);
                }
            }
        }
        if (ACTOR_ACTIVE(luigi))
        {
            /* progress runs to 0x4000 in 0x20 steps */
            START_PATH(luigi, 0x20);
        }
        self->state = hero_pair_place_both_finish_adv_alt;
    }
}

/* Advances hero B's motion; once it is done, sends both heroes back to their
   home targets, puts them in their idle pose facing along their span and
   hands each one over to the finish-rebuild state. */
void hero_pair_place_both_finish_adv_alt(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

/* Plays sound 0x15E, starts action 8 on hero B (0x2066) and on its child (0x2095), releases the
 * child and spawns effect 0x69F at hero B's position, then waits in hero_b_start_step_14th. */
void hero_b_remove_child_fx(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x15E, -1); /* plays sound 0x15E */
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 8, 0x2066, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 8, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    obj_release(luigi->child);
    effect_spawn_at(0x69F, POS_PX(luigi), luigi);
    self->state = hero_b_start_step_14th;
}

/* Once the hero B sprite's flag is set, and the hero's mode is 2 or 4, starts a step of 1/14th
   (rate 0x4000 / 14) with progress reset, then moves on to hero_b_link_list_objs. */
void hero_b_start_step_14th(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (luigiPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 0xE);
        }
        self->state = hero_b_link_list_objs;
    }
}

// Hero B's hit: once its motion has finished, every list entry in mode 4 that isn't shielded
// (data->untargetable) takes the contact action, counted in hero B's count, with a popup (effect 0) where the
// target shows one. Then hero B and its child play action 9 and hero B starts a 32-step motion before
// hero_b_active_anim_place.
void hero_b_link_list_objs(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;
    s32 i;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        for (i = 0; i < 6; i++)
        {
            target = &gWorld->slots[i]->body;
            if (target->mode.bits.side == SIDE_ENEMY && !target->part->attackFlags.bits.untargetable)
            {
                luigi->statusArg.bits.value = 0x55;
                luigi->statusExtra = 0xC0;
                resolve_contact_action(luigi, target, 0, 0,
                                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_THUNDER |
                                           HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
                    effect_spawn_at(0, target->baseX / 0x100 + target->ofsX,
                                    target->baseY / 0x100 + target->ofsY, 0, target);
            }
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 9, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 9, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0x20);
        }
        self->state = hero_b_active_anim_place;
    }
}

/* Pair-move state: advances hero B's motion. When it ends and B is on the field, B takes action 5 (art
 * SPRITE_MARIO, or SPRITE_LUIGI with a pose) and moves 0x28 pixels left of its own target spot, 2 units above
 * its target height, at speed 0x600; then hero_pair_active_place_both takes over. */
void hero_b_active_anim_place(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 0x28,
                          luigi->baseY / 0x100 + luigi->ofsY, 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 2;
            set_motion_offsets(luigi, 0x600);
        }
        self->state = hero_pair_active_place_both;
    }
}

// Steps hero B's motion; once it has arrived, puts both heroes back on their home
// positions in their idle pose (facing by their span) and lets each finish its turn.
void hero_pair_active_place_both(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    /* flags bit 5: the motion has finished */
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        play_sound(0x53, -1);
        /* Hero A: back home, idle pose, done. */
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
        /* Hero B: the same. */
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
