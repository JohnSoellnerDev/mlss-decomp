/* Hero A's child object: spawn, hop onto hero B, and the child's placement and finish steps. */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_child.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/hero_inline.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

/* Idle step: once hero B is idle, hero A (if on the field) restarts its rate and progress and loses its
 * active flag, then hands the body to hero_a_spawn_child. */
void hero_a_step16_when_b_idle(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0x10);
        }
        self->state = hero_a_spawn_child;
    }
}

/* State of a hero pair scene: advances hero A's motion; once it's done, plays sound 0xAF, puts A in anim
 * 0x2036 (when drawn) and spawns its linked child sprite 0x208A, drawn 3 above A (sprite->depth), 14 px
 * further on X and 16 px higher. Then waits in hero_a_child_anim_then_done. */
void hero_a_spawn_child(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *child;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        child = obj_spawn_linked(mario, 0x208A, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->sprite->depth = mario->sprite->depth + 3;
        child->posX += 14 << 8;
        child->posZ += 16 << 8;
        self->state = hero_a_child_anim_then_done;
    }
}

/* State of a hero pair scene: waits for hero A's animation to finish, then plays sound 0x158,
 * puts A (anim 0x2036) and its child sprite into action 1, starts an 80-frame motion for A,
 * clears press.hits/vars[1] and the timer's top 4 bits, and moves on to hero_a_press_pose_cdbd4. */
void hero_a_child_anim_then_done(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x158, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 1, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 80);
        }
        sprite_set_action(mario->child, 1, 0, 0);
        mario->child->sprite->flags.bits.mode = ANIM_LOOP;
        mario->work.press.hits = 0;
        mario->work.vars[1] = 0;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_press_pose_cdbd4;
    }
}

void hero_a_press_pose_cdbd4(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 start;
    s32 full;
    s32 tmode;
    u32 r;
    s32 x;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    start = 0;
    full = PATH_END;
    state_stack_advance_progress(mario);

    if (mario->progress < full)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        x = start;

        if (x < 0)
            x = 0;
        if (x > 0x7FFF)
            x = 0x7FFF;
        if (mario->timer <= x)
        {
            s32 t = mario->progress;

            r = 1;
            if (t >= x)
                goto reached;
        }
        r = 0;
    reached:
        if (r)
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario, start, full))
        {
            set_body_part(mario, 1, 0x1E, 0, 1);
            if ((gSys.keys[1].pressed & 1) != 0)
                SET_TIMING_RESULT(mario, TIMING_HIT);
        }

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (step_reached(mario, full))
            {
                press_mark_a_done();
                SET_TIMING_RESULT(mario, TIMING_MISSED);
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(mario);
            }
            else if (mario->progress <= full)
            {
                if ((gSys.keys[1].pressed & 1) != 0 || (gSys.keys[1].pressed & 3) != 0)
                {
                    press_mark_a_done();
                    if (!press_b_open())
                    {
                        SET_TIMING_RESULT(mario, TIMING_MISSED);
                        body_speed_reset(mario, luigi, target);
                        display_flush();
                        obj_free_parts(mario);
                    }
                }
            }
        }
    }
    tmode = TIMING_RESULT(mario);
    if (tmode != TIMING_PENDING && step_in_window(mario, start, full) && tmode == TIMING_HIT)
    {
        s32 n = mario->work.press.hits++;
        s32 limit;
        if (gWorld->turnFlags.bits.brosLevel == 0)
            limit = 8 - DIV(0x70, n + 0xF);
        else if (gWorld->turnFlags.bits.brosLevel == 1)
            limit = 0x14 - DIV(400, n + 0x15);
        else
            limit = 0x1E - DIV(900, n + 0x1F);
        if (mario->work.press.shots < limit)
        {
            mario->work.press.shots++;
            body_set_pose(3, mario, 0, -0x20);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
    }

    if (mario->flags.motion.done)
    {
        body_speed_reset(mario, luigi, target);
        display_flush();
        obj_free_parts(mario);
        if (mario->work.press.shots > 0)
        {
            luigi->work.press.stage = 0;
            obj_release(mario->child);
            if (ACTOR_ACTIVE(mario))
                mario->state = hero_a_spawn_linked_child;
        }
        else
        {
            play_sound(0xAE, -1);
            if (ACTOR_ACTIVE(mario))
            {
                sprite_set_action(mario, 2, 0x2036, 0);
                mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            sprite_set_action(mario->child, 1, 0x2092, 0);
            mario->child->flags.bits.noShadow = 0;
            mario->child->sprite->flags.bits.mode = ANIM_LOOP;
            if (ACTOR_ACTIVE(mario->child))
            {
                struct Actor *child;
                u16 height;
                s32 dx = (luigi->posX - mario->posX) / 0x200;
                place_targets(mario->child, mario->baseX / 0x100 + mario->ofsX + dx,
                              mario->baseY / 0x100 + mario->ofsY, 0, -1);
                child = mario->child;
                height = 0x28;
                child->arcHeight = height;
                set_motion_offsets(mario->child, 0x500);
            }
            self->state = hero_a_child_place_on_b;
        }
    }
}

/* Moves hero A's child until its motion is done. Then sound 0x9C plays and an active child jumps
   (height 0x28, offsets 0x500) to hero B's spot: 6 px right of hero B's target plus its offsets, at
   height 0xC. hero_a_child_fade_b_step30 takes over. */
void hero_a_child_place_on_b(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    u16 height;
    struct Actor *child;

    step_motion(mario->child);
    if (mario->child->flags.motion.done)
    {
        play_sound(0x9C, -1);
        if (ACTOR_ACTIVE(mario->child))
        {
            place_targets(mario->child, luigi->baseX / 0x100 + luigi->ofsX + 6,
                          luigi->baseY / 0x100 + luigi->ofsY, 0xC, -1);
            child = mario->child;
            height = 0x28;
            child->arcHeight = height;
            set_motion_offsets(mario->child, 0x500);
        }
        self->state = hero_a_child_fade_b_step30;
    }
}

/* Moves hero A's child (jumping onto hero B) until its motion is done. Then the child stops its action and is
 * drawn one priority step in front of hero B (drawDepth), sound 0x104 plays, hero B plays action 0 (sprite
 * 0x2065) and restarts its progress over 30 frames, and hero_b_follow_tracked takes over. */
void hero_a_child_fade_b_step30(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario->child);
    if (mario->child->flags.motion.done)
    {
        sprite_set_action(mario->child, 0, 0, 0);
        mario->child->flags.bits.noShadow = 0;
        mario->child->sprite->flags.bits.mode = ANIM_LOOP;
        mario->child->drawDepth = luigi->drawDepth - 1;
        play_sound(0x104, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2065, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0x1E);
        }
        self->state = hero_b_follow_tracked;
    }
}

/* Waits out hero B's 30-frame progress window (started by hero_a_child_fade_b_step30). Then sound
   0xA7 plays, hero B plays action 1 (sprite 0x2065) and walks at speed 0x380 to 16 px left of the
   tracked object's last position (its sprite's y offset added), and hero_b_child_follow_partner
   takes over. */
void hero_b_follow_tracked(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0xA7, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 1, 0x2065, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            s32 offsetY = luigi->sprite->y;
            place_targets(luigi, obj_last_x(tracked_obj()) - 0x10, obj_last_y(tracked_obj()) + offsetY, 0,
                          -1);
            set_motion_start(luigi, 0x380);
        }
        self->state = hero_b_child_follow_partner;
    }
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */

/* Hero B moves toward its target, carrying hero A's child along in X. On arrival an active hero A
 * starts action 3 (0x2036); hero B and hero A's child jump 0x10E pixels to the right and onto the
 * partner's Y, an active hero B walks to 8 pixels right of the partner's target point (speed
 * 0x380), and the state moves on to hero_b_active_link_partner_anchor. */
void hero_b_child_follow_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 3, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->posX += 0x10E00;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += 0x10E00;
        mario->child->posY = target->posY;
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX + 8,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            set_motion_start(luigi, 0x380);
        }
        self->state = hero_b_active_link_partner_anchor;
    }
}

/* Hero B moves toward its target, carrying hero A's child along in X. On arrival it plays sound 0x55, resets
 * its scale, resolves the contact with its partner and, while the partner is shown or linked (data staysUp),
 * spawns effect 0x7D at the partner's target point. An active hero B then starts action 2 (0x2065), and the
 * state moves on to hero_b_finish_child_anim9_alt. */
void hero_b_active_link_partner_anchor(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            effect_spawn_at(0x7D, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                            0, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 2, 0x2065, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_finish_child_anim9_alt;
    }
}

/*
 * Hero pair state: once hero B's sprite animation has played out, plays sound 0x53 and sends hero B
 * and then hero A (each only while active) to the rest position in its data (8.8 fixed point, speed
 * 0x400), gives it the standing action, faces it along its move, clears its sprite mode and hands
 * it to enter_finish_rebuild.
 */
void hero_pair_place_both_finish_sprite(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);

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
    }
}

/* Hero A spawns a linked child object just in front of it and links its partner; the child,
 * hero A and hero B start their actions, A's child flies to hero B, then A waits in
 * hero_a_child_window_eb9c. */
void hero_a_spawn_linked_child(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;
    struct Actor *aChild;
    u16 height;

    self->target->part->battleFlags.bits.staysUp = 1;
    mario->work.press.shots--;
    child = obj_spawn_linked(mario, 0, NULL);
    /* drawn right above hero A, 14 px ahead and 16 px up */
    child->drawDepth = mario->drawDepth + 1;
    child->posX += 0xE00;
    child->posZ += 0x1000;
    child->flags.bits.noShadow = 0;
    child->flags.bits.ownDepth = 1;
    child->sprite->depth = mario->sprite->depth - 3;
    play_sound(0x9C, -1);
    if (ACTOR_ACTIVE(child))
    {
        sprite_set_action(child, 1, 0x2092, 0);
        child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 2, 0x2036, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0, 0x2054, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario->child))
    {
        place_targets(mario->child, luigi->baseX / 0x100 + luigi->ofsX + 6,
                      luigi->baseY / 0x100 + luigi->ofsY, 0xC, -1);
        aChild = mario->child;
        height = 0x64;
        aChild->arcHeight = height;
        set_motion_offsets(mario->child, 0x400);
    }
    SET_TIMING_RESULT(mario->child, TIMING_PENDING);
    self->state = hero_a_child_window_eb9c;
}

/* Hero A's child steps through a window: speed and layer changes at the first mark, a body part
   and the B key for hero B inside the window, the end mark, then hero B's pose or the next state. */
void hero_a_child_window_eb9c(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    step_motion(mario->child);
    rate = mario->child->motionStart;
    lead24 = stepEnd - rate * 24;
    lead22 = stepEnd - (rate * 12 - rate) * 2;
    mid = lead22;
    stepEnd -= rate * 9;

    if (mario->child->progress < stepEnd)
    {
        mario->child->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario->child) == TIMING_PENDING)
    {
        if (step_reached(mario->child, lead24))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario->child, mid, stepEnd))
        {
            set_body_part(luigi, 2, 0, -0x28, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                obj_free_parts(luigi);
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(mario->child, TIMING_PENDING);
                mario->child->u.timing |= 0x2000;
            }
        }

        if (TIMING_RESULT(mario->child) == TIMING_PENDING)
        {
            if (step_reached(mario->child, stepEnd))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(mario->child, TIMING_PENDING);
                mario->child->u.timing |= 0x1000;
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(luigi);
            }
            else if (mario->child->progress <= stepEnd && (gSys.keys[1].pressed & 2) != 0)
            {
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(mario->child, TIMING_PENDING);
                    mario->child->u.timing |= 0x1000;
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                }
            }
        }
    }
    timerMode = TIMING_RESULT(mario->child);

    if (timerMode != TIMING_PENDING && step_in_window(mario->child, lead22, stepEnd) &&
        timerMode == TIMING_HIT)
    {
        if (luigi->work.press.stage <= 1)
        {
            luigi->work.press.stage++;
            body_set_pose(1, luigi, 0, -0x28);
        }
        else
        {
            body_set_pose(2, luigi, 0, -0x28);
        }
        mario->state = NULL;
        if (ACTOR_ACTIVE(mario->child))
            mario->child->state = hero_b_anim_and_step_rate8;
        return;
    }

    if (!mario->child->flags.motion.done)
        return;

    sprite_set_action(mario->child, 0, 0, 0);
    mario->child->flags.bits.noShadow = 1;
    mario->child->sprite->flags.bits.mode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    play_sound(0x104, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0, 0x2065, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 0x1E);
    }
    self->state = hero_b_follow_tracked_place;
}

/* Advances hero B's motion until it's done. Then plays sound 0xA7 and, if hero B is in mode 2 or 4, gives it
 * sprite action 0x2065 and starts it (speed 0x380) toward 16 pixels left of the tracked object's last
 * position, its Y shifted by hero B's own Y; then moves on to hero_b_match_partner. */
void hero_b_follow_tracked_place(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0xA7, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 1, 0x2065, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            s32 ownY = luigi->posY / 0x100;
            place_targets(luigi, obj_last_x(tracked_obj()) - 0x10, obj_last_y(tracked_obj()) + ownY, 0, -1);
            set_motion_start(luigi, 0x380);
        }
        self->state = hero_b_match_partner;
    }
}

/*
 * Moves hero B on toward its motion target, carrying hero A's child along by the same
 * x step. Once B arrives: plays A's action 3 (0x2036), shifts B and A's child 270 px
 * to the right onto the partner's row, then sends B to 8 px right of the partner's
 * target (speed 0x380) and goes on to hero_b_partner_link_fx.
 */
void hero_b_match_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 3, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        // 270 px in 8.8 fixed point.
        luigi->posX += 0x10E00;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        mario->child->posX += 0x10E00;
        mario->child->posY = target->posY;
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX + 8,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            set_motion_start(luigi, 0x380);
        }
        self->state = hero_b_partner_link_fx;
    }
}

/*
 * Moves hero B on toward its motion target, carrying hero A's child along by the same x step. Once B arrives:
 * unlinks the partner, plays sound 0x63, resets B's cc bits and scale, resolves B's contact with the partner
 * and counts it, spawns effect 0x7D at the partner when it still has hp left (or staysUp), plays B's action 2
 * (0x2065) and goes on to hero_b_finish_child_anim9.
 */
void hero_b_partner_link_fx(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    mario->child->posX += luigi->posX - luigi->baseX;
    if (luigiPart->body.flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x63, -1); /* plays sound 0x63 */
        luigiPart->body.statusArg.bits.value = 0;
        luigiPart->body.statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            effect_spawn_at(0x7D, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                            0, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 2, 0x2065, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_finish_child_anim9;
    }
}

/* Waits for hero B's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_place_both_finish_sprite_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Plays sound 0xAF; hero B (if active) takes action 2 (0x2054) in sprite mode 1 and starts a new
 * progress over 8 frames (rate 0x4000 / 8), then the state goes on with
 * hero_pair_place_partner_height. */
void hero_b_anim_and_step_rate8(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0xAF, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 2, 0x2054, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 8);
    }
    self->state = hero_pair_place_partner_height;
}

/*
 * Steps hero B's state stack and this body's motion; once hero B has reached its target: sound 0x7D,
 * and (if active) sends this body jumping (speed 0x800) to 10 px below the partner's top, the jump's
 * height being the partner's top height plus 0x400 / (h * h / 64 + 32). Then faces it the other way,
 * clears both repeat counts and goes on to hero_a_release_body_cf9f4.
 */
void hero_pair_place_partner_height(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 height;

    state_stack_advance_progress(luigi);
    step_motion(self);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7D, -1);
        if (ACTOR_ACTIVE(self))
        {
            place_targets(self, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          target->baseZ / 0x100 + target->ofsZ - 10, -1);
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
            height = height + target->baseZ / 0x100;
            height = height + DIV(0x400, (height * height) / 64 + 32);
            self->arcHeight = height;
            set_motion_offsets(self, 0x800);
        }
        self->sprite->oam.bits.flipX = 1;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->work.press.waiting = 1;
        SET_TIMING_RESULT(self, TIMING_PENDING);
        self->state = hero_a_release_body_cf9f4;
    }
}

/* Hero A releases its body: it copies the body's step, rate and progress, then (while the mode bits
   0xC0 are set) runs its step window, where the A key sets the top nibble of its timer (a pending
   command, low 12 bits kept). A pending command of 2 hands the hero on to hero_a_place_targets_anim5
   or body_step_if_near_hero_a. Once the body's flag 0x20 is set, the contact is dropped, the body is
   released, and both heroes get their targets, sprite actions and finish rebuild again. */
void hero_a_release_body_cf9f4(struct Actor *self)
{
    s32 stepLo;
    s32 stepLoAfter;
    s32 stepEnd;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 rate;
    s32 leadStep;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    step_motion(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        rate = mario->motionStart;
        leadStep = rate * 2;
        stepLo = rate << 2;
        stepLoAfter = stepLo;
        stepEnd = rate * 9;

        if (mario->progress < stepEnd)
            mario->flags.bits.absTarget = 0;

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (step_reached(mario, leadStep))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_30(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                sprite_objects_draw_obj_tiles(0x4C, 0xC);
            }

            if (step_in_window(mario, stepLo, stepEnd))
            {
                set_body_part(mario, 0xFF000001, 0x18, -0x18, 0);
                if ((gSys.keys[1].pressed & 1) != 0)
                {
                    body_set_pose(7, mario, 0x20, -0x20);
                    obj_free_parts(mario);
                    press_mark_a_done();
                    if (!press_b_open())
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
                    press_mark_a_done();
                    SET_TIMING_RESULT(mario, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(mario);
                }
                else if (mario->progress <= stepEnd)
                {
                    if ((gSys.keys[1].pressed & 0xFF000001) != 0 || (gSys.keys[1].pressed & 3) != 0)
                    {
                        press_mark_a_done();
                        if ((gWorld->mode.bits.pressOpen & 0xFFFFFE) == 0)
                        {
                            SET_TIMING_RESULT(mario, TIMING_MISSED);
                            body_speed_reset(mario, luigi, target);
                            display_flush();
                            obj_free_parts(mario);
                            body_set_pose(6, mario, 0x20, -0x20);
                        }
                    }
                }
            }
        }
        timerMode = TIMING_RESULT(mario);

        if (timerMode != TIMING_PENDING && step_in_window(mario, stepLoAfter, stepEnd) &&
            timerMode == TIMING_HIT)
        {
            if (ACTOR_ACTIVE(self))
                self->state = body_step_if_near_hero_a;
            if (ACTOR_ACTIVE(mario))
                mario->state = hero_a_place_targets_anim5;
            return;
        }
    }

    if (mario->work.press.shots > 0 && step_reached(self, stepEnd) && self->work.press.waiting != 0)
    {
        self->work.press.waiting = 0;
        if (ACTOR_ACTIVE(mario))
            mario->state = hero_a_spawn_linked_child;
    }

    if (!self->flags.motion.done)
        return;

    play_sound(0x63, -1);
    self->statusArg.bits.value = 0x28;
    self->statusExtra = 0x100;
    resolve_contact_action(self, target, 0, 0,
                           HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_FIRE | HIT_PIERCES |
                               HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        effect_spawn_at(0x6A, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY, 0,
                        target);
    obj_release(self);
    if (mario->child != NULL)
        return;
    if (mario->work.press.shots > 0)
        return;

    target->part->battleFlags.bits.staysUp = 0;
    if (target->part->hp == 0)
        obj_stop(target);

    HERO_RETURN_HOME(luigi, 0x400);

    HERO_RETURN_HOME(mario, 0x400);
}

/*
 * State of an object hero A threw: it glides towards hero A in x/y (by 26/256 every frame) and
 * sinks towards z 0x5000. Once it is down to 0x80 above its target z it plays sound 0x120 and
 * lands on the oldest object in A's child list (the last one): a later object is released and
 * counts as one more on the oldest (vars[0], which the oldest itself resets to 0). Every odd count
 * while the oldest's animation is at most 0xA, the pile grows: the oldest plays its next
 * animation (step bits = count / 3) and goes to body_anim_next_then_end; otherwise an active
 * oldest object goes to hero_start_step_eighth.
 */
void hero_body_blend_to_a(struct Actor *self)
{
    struct Actor *node = &gWorld->slots[SLOT_MARIO]->body;
    u32 count;
    void (*next)(struct Actor *);

    self->posX = (self->posX * 0xE6 + node->posX * 0x1A) / 256;
    self->posY = (self->posY * 0xE6 + node->posY * 0x1A) / 256;
    self->posZ = (self->posZ * 0xE6 + 0x82000) / 256; /* 0x82000 = 0x1A * 0x5000 */
    if (self->baseZ + 0x80 < self->posZ)
        return;
    play_sound(0x120, -1); /* plays sound 0x120 */
    self->posZ -= 0x300;
    /* the oldest child: the end of hero A's child list */
    for (;;)
    {
        node = node->child;
        if (node->child == NULL)
            break;
    }
    if (self != node)
    {
        obj_release(self);
        self = node;
    }
    else
    {
        self->work.vars[0] = 0;
    }
    count = self->work.vars[0] + 1;
    self->work.vars[0] = count;
    if ((((u8)count ^ 1) & 1) != 0 || self->sprite->anim > 0xA)
    {
        if (ACTOR_ACTIVE(self))
            next = hero_start_step_eighth;
        else
            return;
    }
    else
    {
        self->showFlags.bits.shadow = DIV(count, 3);
        sprite_set_action(self, self->sprite->anim + 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        next = body_anim_next_then_end;
    }
    self->state = next;
}

/* Starts an eighth-of-a-step motion on an active hero body: the rate is
   one eighth of full speed (0x4000 / 8), progress restarts at 0, the
   motion-done flag is cleared, and the body advances until it is set. */
void hero_start_step_eighth(struct Actor *self)
{
    if (ACTOR_ACTIVE(self))
    {
        START_PATH(self, 8);
    }
    self->state = body_advance_end_if_active;
}

/*
 * Sets bits 6-7 of gWorld->mode.byte. If hero A is shown (ACTOR_ACTIVE), he hops 0x14 high
 * (set_motion_offsets, speed 0x800) from where he stands to that spot plus his ofsX/ofsY, then
 * plays action 5 (arg SPRITE_MARIO without a pose, SPRITE_LUIGI with one) with sprite mode 1. His sprite is
 * mirrored either way; next state: hero_pair_clear_anim_mirror.
 */
void hero_a_place_targets_anim5(struct Actor *self)
{
    struct Actor *mario;
    u16 arcHeight;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, (mario->baseX / 256) + mario->ofsX, (mario->baseY / 256) + mario->ofsY, 0, -1);
        arcHeight = 0x14;
        mario->arcHeight = arcHeight;
        set_motion_offsets(mario, 0x800);
    }
    if (ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_JUMP);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    mario->sprite->oam.bits.flipX = 1;
    self->state = hero_pair_clear_anim_mirror;
}

/* State: steps hero A's hop from hero_a_place_targets_anim5. When it lands, plays sound 0x65, puts
   both heroes that are shown back to action 0 unmirrored with sprite mode 0, then mirrors hero A
   again and continues in hero_a_spawn_child_counted. */
void hero_pair_clear_anim_mirror(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x65, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, -1, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        mario->sprite->oam.bits.flipX = 1;
        self->state = hero_a_spawn_child_counted;
    }
}

/*
 * Hero A's scripted sequence, one spawn per call while A's counter press.shots lasts: each call spawns
 * object 0x208A as A's newest child (obj_spawn_linked puts it at the head of A's child list), 14
 * pixels ahead of A and 16 up, plays A's and B's press poses and sends the new object in a 0x64-high
 * jump to 6 pixels right of B's target; then waits in hero_a_step_press_pose_d0878. Once the counter
 * is used up and A's child has stopped, A goes to hero_a_place_at_b_target.
 * ((mode & 6) == 2 or 4: a body that is shown and can be animated.)
 */
void hero_a_spawn_child_counted(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *spawned;
    struct Actor *newest;
    struct Actor *jumper;
    u16 height;

    if (mario->work.press.shots <= 0)
    {
        if (mario->child->state == NULL && ACTOR_ACTIVE(mario))
        {
            mario->state = hero_a_place_at_b_target;
        }
    }
    else
    {
        play_sound(0x9C, -1);
        mario->work.press.shots--;
        spawned = obj_spawn_linked(mario, 0x208A, NULL);
        spawned->posX += 0xE00;
        spawned->posZ += 0x1000;
        spawned->flags.bits.noShadow = 0;
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = mario->sprite->depth - 3;
        if (ACTOR_ACTIVE(spawned))
        {
            sprite_set_action(spawned, 1, 0x2092, 0);
            spawned->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 2, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->sprite->oam.bits.flipX = 0;
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2054, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        newest = mario->child;
        /* it jumps to 6 pixels right of B's target, 12 up */
        if (ACTOR_ACTIVE(newest))
        {
            place_targets(newest, (luigi->baseX / 256) + luigi->ofsX + 6, (luigi->baseY / 256) + luigi->ofsY,
                          0xC, -1);
            jumper = mario->child;
            height = 0x64;
            jumper->arcHeight = height;
            set_motion_offsets(mario->child, 0x400);
        }
        SET_TIMING_RESULT(mario->child, TIMING_PENDING);
        self->state = hero_a_step_press_pose_d0878;
    }
}

/* Hero A steps while the B key is held in the press window: poses and frames change at the
   window marks, a press sets the timer mode, and the end of the press hands the body on. */
void hero_a_step_press_pose_d0878(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 rate;
    s32 lead24;
    s32 lead22;
    s32 mid;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    step_motion(mario->child);
    rate = mario->child->motionStart;
    lead24 = end - rate * 24;
    lead22 = end - (rate * 12 - rate) * 2;
    mid = lead22;
    end -= rate * 9;

    if (mario->child->progress < end)
    {
        mario->child->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario->child) == TIMING_PENDING)
    {
        if (step_reached(mario->child, lead24))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_50(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario->child, mid, end))
        {
            set_body_part(luigi, 2, 0, -0x28, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                body_set_pose(1, luigi, 0, -0x28);
                obj_free_parts(luigi);
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(mario->child, TIMING_PENDING);
                mario->child->u.timing |= 0x2000;
            }
        }

        if (TIMING_RESULT(mario->child) == TIMING_PENDING)
        {
            if (step_reached(mario->child, end))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(mario->child, TIMING_PENDING);
                mario->child->u.timing |= 0x1000;
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(luigi);
            }
            else if (mario->child->progress <= end && (gSys.keys[1].pressed & 2) != 0)
            {
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(mario->child, TIMING_PENDING);
                    mario->child->u.timing |= 0x1000;
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                    body_set_pose(6, luigi, 0, -0x28);
                }
            }
        }
    }
    tmode = TIMING_RESULT(mario->child);

    if (tmode != TIMING_PENDING && step_in_window(mario->child, lead22, end) && tmode == TIMING_HIT)
    {
        if (luigi->work.press.stage <= 1)
        {
            luigi->work.press.stage++;
            body_set_pose(1, luigi, 0, -0x28);
        }
        else
        {
            body_set_pose(2, luigi, 0, -0x28);
        }
        mario->state = NULL;
        if (ACTOR_ACTIVE(mario->child))
            mario->child->state = hero_b_anim_and_step_rate8_alt;
        return;
    }

    if (!mario->child->flags.motion.done)
        return;

    play_sound(0x104, -1);
    sprite_set_action(mario->child, 0, 0, 0);
    mario->child->flags.bits.noShadow = 1;
    mario->child->sprite->flags.bits.mode = ANIM_LOOP;
    mario->child->drawDepth = luigi->drawDepth - 1;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 4, 0x2036, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 3, 0x2065, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_child_finish_place;
}

/* Once hero B's animation is done: plays sound 0x11F, B (if shown) plays pose 0x2054's follow-up
 * SPRITE_LUIGI, A's child is released and, if shown, sent to A's target (plus A's offsets, 8 up) with
 * set_motion_speed_aux(0, 0x66). Then waits in hero_a_child_wait_active. */
void hero_a_child_finish_place(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x11F, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, HERO_STAND, SPRITE_LUIGI, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        obj_release(mario->child);
        if (ACTOR_ACTIVE(mario->child))
        {
            place_targets(mario->child, (mario->baseX / 256) + mario->ofsX,
                          (mario->baseY / 256) + mario->ofsY, (mario->baseZ / 256) + 8, -1);
            set_motion_speed_aux(mario->child, 0, 0x66);
        }
        self->state = hero_a_child_wait_active;
    }
}

/*
 * Steps hero A's child until its motion reaches the target. Then clears slot 0x9C and, for each of
 * hero A and its child that is in an active mode, places it on its partner (hero A plays action 5
 * with arg 0x2036 in sprite mode 1). The body moves on to hero_pair_place_both_finish_a_idle.
 */
void hero_a_child_wait_active(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion_scaled(mario->child);
    if (mario->child->flags.motion.done)
    {
        play_sound(0x9C, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario->child))
        {
            mario->child->state = hero_child_place_on_partner;
        }
        self->state = hero_pair_place_both_finish_a_idle;
    }
}

/* Once hero A's sprite animation has ended and it carries no child: plays sound slot 0x53, and each
   hero in turn (B, then A) walks back to its home spot (its data's target, in 1/256 pixels), takes
   its idle action facing along its span, and clears its state to enter the finish rebuild. */
void hero_pair_place_both_finish_a_idle(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (!mario->sprite->flags.bits.animDone)
        return;
    if (mario->child != NULL)
        return;
    play_sound(0x53, -1);
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        HERO_WALK_HOME(luigi, 0x400);
    }
    HERO_REST_AND_END(luigi);
    HERO_RETURN_HOME(mario, 0x400);
}

/* Child state set by hero_a_child_wait_active: if hero A's child is in play, it jumps (height 0x20,
 * speed 0x800) onto its partner's target plus the partner's offsets, 8 px lower. Then it goes on to
 * hero_a_child_link_partner_fx. */
void hero_child_place_on_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct Actor *child = mario->child;
    struct Actor *jumper;
    u16 height;

    if (ACTOR_ACTIVE(child))
    {
        place_targets(child, (target->baseX / 256) + target->ofsX, (target->baseY / 256) + target->ofsY,
                      (target->baseZ / 256) + target->ofsZ - 8, -1);
        jumper = mario->child;
        height = 0x20;
        jumper->arcHeight = height;
        set_motion_offsets(mario->child, 0x800);
    }
    self->state = hero_a_child_link_partner_fx;
}

/* Body state: steps the motion of hero A's child. Once that motion ends: clears the partner's partnerLinked
 * bit, plays sound 0x55, sets the child's cc to 0x46 and scale to 0x100, resolves the child's hit on the
 * partner and counts it, spawns effect 0x7D at the partner's spot when the partner shows its timer or has
 * staysUp, and goes on to hero_a_child_remove. */
void hero_a_child_link_partner_fx(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    step_motion(mario->child);
    if (mario->child->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x55, -1);
        mario->child->statusArg.bits.value = 0x46;
        mario->child->statusExtra = 0x100;
        resolve_contact_action(mario->child, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_FIRE | HIT_PIERCES |
                                   HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
        mario->child->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            /* positions are 24.8 fixed point */
            effect_spawn_at(0x7D, (target->baseX / 256) + target->ofsX, (target->baseY / 256) + target->ofsY,
                            0, target);
        }
        self->state = hero_a_child_remove;
    }
}

/* Plays sound 0xAF; hero B (if active) takes action 2 (0x2054) in sprite mode 1 and starts a new
 * progress over 8 frames (rate 0x4000 / 8), then the state goes on with
 * body_place_at_partner_target. */
void hero_b_anim_and_step_rate8_alt(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0xAF, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 2, 0x2054, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 8);
    }
    self->state = body_place_at_partner_target;
}

/* Body state: advances hero B's state stack and steps this body's motion. Once hero B's motion sets
 * flag 0x20: sets slot 0x7D and (when active) sends the body in an arc onto its partner's target
 * position (10 below it), the arc as high as the partner's top plus a bit more for low tops, at
 * speed 0x800. Then flips the sprite, keeps only the low 12 bits of both timers and goes on with
 * body_step_window_d16c0. */
void body_place_at_partner_target(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    step_motion(self);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7D, -1);
        if (ACTOR_ACTIVE(self))
        {
            /* positions are 24.8 fixed point */
            s32 arcHeight;
            s32 sq;

            place_targets(self, (target->baseX / 256) + target->ofsX, (target->baseY / 256) + target->ofsY,
                          (target->baseZ / 256) + target->ofsZ - 10, -1);
            /* the target's top: its own z offset if it is its object's main self, else its frame's */
            if (target == &target->part->body)
            {
                arcHeight = target->ofsZ;
            }
            else
            {
                find_frame_entry(target, 0);
                arcHeight = target->boxMaxZ;
            }
            arcHeight += target->baseZ / 256;
            sq = arcHeight * arcHeight;
            arcHeight = arcHeight + DIV(0x400, (sq / 0x40) + 0x20);
            self->arcHeight = arcHeight;
            set_motion_offsets(self, 0x800);
        }
        self->sprite->oam.bits.flipX = 1;
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->work.press.waiting = 1;
        SET_TIMING_RESULT(self, TIMING_PENDING);
        self->state = body_step_window_d16c0;
    }
}

/* Hero A follows the step body: copies its progress and rate, sets the body part and pose on the
   A key inside the window, ends the step at its last mark, and when the timer mode is 2 switches
   the heroes' states. Otherwise it finishes the body with a contact effect at the partner. */
void body_step_window_d16c0(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 windowStart;
    s32 windowStart2;
    s32 windowEnd;
    s32 rate;
    s32 leadMark;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(self);
    mario->timer = self->timer;
    mario->motionStart = self->motionStart;
    mario->progress = self->progress;
    rate = mario->motionStart;
    leadMark = rate * 2;
    windowStart = rate * 4;
    windowStart2 = windowStart;
    windowEnd = rate * 9;

    if (mario->progress < windowEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, leadMark, 30, mario, luigi, target);
        PRESS_WINDOW(mario, windowStart, windowEnd, mario, A_BUTTON, 0x18, -0x18, 1, 0x20, -0x20, mario,
                     luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, windowEnd, mario, A_BUTTON, 0x20, -0x20, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);

    if (timerMode != TIMING_PENDING && step_in_window(mario, windowStart2, windowEnd) &&
        timerMode == TIMING_HIT)
    {
        if (ACTOR_ACTIVE(self))
            self->state = body_step_if_near_hero_a;
        if (ACTOR_ACTIVE(mario))
            mario->state = hero_a_place_targets_anim5;
        return;
    }

    if (step_reached(self, windowEnd) && self->work.press.waiting != 0)
    {
        self->work.press.waiting = 0;
        if (ACTOR_ACTIVE(mario))
            mario->state = hero_a_spawn_child_counted;
    }

    if (!self->flags.motion.done)
        return;

    play_sound(0x63, -1);
    self->statusArg.bits.value = 0x28;
    self->statusExtra = 0x100;
    resolve_contact_action(self, target, 0, 0,
                           HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_FIRE | HIT_PIERCES |
                               HIT_REACHES | HIT_POISONS_SHORT | HIT_POPUP_ON_BODY);
    self->count++;
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        effect_spawn_at(0x6A, target->baseX / 256 + target->ofsX, target->baseY / 256 + target->ofsY, 0,
                        target);
    }
    self->state = body_finish_object;
}

/* Hero A jumps onto hero B's head: plays sound 0x2B (play_sound queues a sound
 * id/volume), sets A's jump animation, aims its motion at B's target position (0x14 below
 * the offset top) with an arc as high as B plus a little, then continues with
 * hero_a_place_at_child_target, which squashes B as A lands. */
void hero_a_place_at_b_target(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 height;

    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(&marioPart->body))
    {
        HERO_SET_ACTION(mario, HERO_JUMP);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    mario->sprite->oam.bits.flipX = 1;
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, luigi->baseX / 0x100 + luigi->ofsX, luigi->baseY / 0x100 + luigi->ofsY,
                      luigi->baseZ / 0x100 + luigi->ofsZ - 0x14, -1);
        /* B's height: its own Z offset, or the current animation frame's. */
        if (luigi == &luigi->part->body)
        {
            height = luigi->ofsZ;
        }
        else
        {
            find_frame_entry(luigi, 0);
            height = luigi->boxMaxZ;
        }
        height += luigi->baseZ / 0x100;
        height += DIV(4, height * height / 0x40 + 2);
        mario->arcHeight = height;
        set_motion_offsets(mario, 0x500);
    }
    self->state = hero_a_place_at_child_target;
}

/* Hero A falls onto hero B: while A is below its target height and inside B's top, B's sprite is squashed by
 * A's height. When A's motion ends it plays sound 0x2B, unmirrors, aims a small arc at its child's target
 * (0x14 left of it), sets action 0x2036 and goes on to hero_a_step_window_20e8. */
void hero_a_place_at_child_target(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *mario;
    struct Actor *luigi;
    s32 squashHeight;
    s32 zA;
    s32 x;
    s32 t;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    step_motion(mario);
    squashHeight = luigiPart->body.ofsZ - 4;
    zA = mario->posZ;
    if (zA < mario->baseZ && zA < luigi->posZ + (squashHeight << 8))
    {
        luigi->sprite->scaleY = DIV(zA, squashHeight);
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2B, -1);
        mario->sprite->oam.bits.flipX = 0;
        if (ACTOR_ACTIVE(mario))
        {
            t = mario->child->baseX;
            if (t < 0)
                t += 0xff;
            x = (t >> 8) + mario->child->ofsX - 0x14;
            t = mario->child->baseY;
            if (t < 0)
                t += 0xff;
            place_targets(mario, x, (t >> 8) + mario->child->ofsY, mario->child->baseZ / 0x100, -1);
            t = mario->child->baseZ;
            if (t < 0)
                t += 0xff;
            mario->arcHeight = (t >> 8) + 2;
            set_motion_offsets(mario, 0x500);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        mario->u.dx &= 0xFFF;
        self->state = hero_a_step_window_20e8;
    }
}

/* Hero A steps through the timing window: hero B's sprite grows to full size, speeds and layers
   change at the window marks, the A key in the window sets a pose, then the next state. */
void hero_a_step_window_20e8(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 full;
    s32 rate;
    s32 start;
    s32 end;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(mario);

    if (luigi->sprite->scaleY <= 0xFF)
    {
        luigi->sprite->scaleY += 0x10;
        if (luigi->sprite->scaleY > 0x100)
            luigi->sprite->scaleY = 0x100;
    }

    rate = mario->motionStart;
    start = -(rate << 2) + 0x4000;
    full = PATH_END;
    end = full + (rate << 3);

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (mario->u.dx >> 12 == 0)
    {
        if (step_reached(mario, start))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_40(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario, full, end))
        {
            set_body_part(mario, 1, 0x20, 0, 0);
            if ((gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(2, mario, 0x2E, 0);
                obj_free_parts(mario);
                press_mark_a_done();
                if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                {
                    if (gWorld->brosFlags.bits.slowPress)
                        body_speed_100(mario, luigi, target);
                    else
                        body_speed_100(mario, luigi, target);
                    display_flush();
                }
                mario->u.dx = (mario->u.dx & 0xFFF) | 0x2000;
            }
        }

        if (mario->u.dx >> 12 == 0)
        {
            if (step_reached(mario, end))
            {
                press_mark_a_done();
                mario->u.dx = (mario->u.dx & 0xFFF) | 0x1000;
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_100(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                display_flush();
                obj_free_parts(mario);
            }
            else if (mario->progress <= end)
            {
                if ((gSys.keys[1].pressed & 1) != 0 || (gSys.keys[1].pressed & 3) != 0)
                {
                    press_mark_a_done();
                    if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                    {
                        mario->u.dx = (mario->u.dx & 0xFFF) | 0x1000;
                        if (gWorld->brosFlags.bits.slowPress)
                            body_speed_100(mario, luigi, target);
                        else
                            body_speed_100(mario, luigi, target);
                        display_flush();
                        obj_free_parts(mario);
                        body_set_pose(6, mario, 0x2E, 0);
                    }
                }
            }
        }
    }
    tmode = (u16)mario->u.dx >> 12;
    if (tmode != 0 && step_in_window(mario, full, end) && tmode > 1)
    {
        mario->u.dx &= 0xFFF;
        enter_state(self, hero_a_child_next_state_anim);
        return;
    }

    if (step_reached(mario, full) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 8, 0x2036, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x88, -1);
    child = mario->child;
    if (ACTOR_ACTIVE(child))
        child->state = body_place_at_midpoint;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 9, 0x2036, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_a_place_own_target_anim11;
}

/* State handler: once hero A's current animation has finished, aim its motion back down to
 * its own target position on the ground (z 0) with speed 0 and acceleration 0x66, play
 * action 0xB, and continue with hero_a_step_scaled_fx, which steps that motion. */
void hero_a_place_own_target_anim11(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY, 0,
                          -1);
            set_motion_speed_aux(mario, 0, 0x66);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xB, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_step_scaled_fx;
    }
}

/* State handler: moves hero A on its accelerating fall back to its own target (set up by
 * hero_a_place_own_target_anim11); once it has landed it plays sound 0x2E, spawns landing dust
 * (effect 0x1E) where it stands, plays action 0xC (art 0x2036) if it is on the field and hands
 * over to hero_pair_place_both_rebuild. */
void hero_a_step_scaled_fx(struct Actor *self)
{
    struct Actor *mario;
    s32 x;
    s32 y;
    s32 z;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    step_motion_scaled(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        /* positions are 8.8 fixed point, rounded toward 0 */
        x = mario->posX;
        if (x < 0)
            x += 0xff;
        x >>= 8;
        y = mario->posY;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        z = mario->posZ;
        if (z < 0)
            z += 0xff;
        z >>= 8;
        effect_spawn_at(0x1E, x, y, z, mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xC, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = (void(*))hero_pair_place_both_rebuild;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, play sound 0x53
 * (play_sound queues the song) and send both heroes (B first, then A) walking
 * back to their home positions stored in their BodyData. Each hero on the field
 * gets the walk action (SPRITE_LUIGI_REST if it has a pose, else SPRITE_MARIO_REST), faces the way it
 * walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_both_rebuild(void)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* When the body is active, places it at the midpoint of its own and its partner's targets, sets its jump
 * arc from the Z target, then moves to body_place_at_midpoint_arc. */
void body_place_at_midpoint(struct Actor *self)
{
    s32 midX;
    s32 sumX;
    s32 sumY;
    s32 sumZ;
    struct Actor *target;

    target = self->target;
    if (ACTOR_ACTIVE(self))
    {
        sumX = target->baseX + self->baseX;
        if (sumX < 0)
            sumX += 0xff;
        midX = ((sumX >> 8) + target->ofsX) / 2;
        sumY = target->baseY + self->baseY;
        if (sumY < 0)
            sumY += 0xff;
        place_targets(self, midX, ((sumY >> 8) + target->ofsY) / 2, 0, -1);
        sumZ = self->baseZ;
        if (sumZ < 0)
            sumZ += 0xff;
        self->arcHeight = (sumZ >> 8) + 2;
        set_motion_offsets(self, 0x300);
    }
    self->state = body_place_at_midpoint_arc;
}

/* Second hop towards the partner: once the body's motion is done (sound 0x9C), it aims at the midpoint
 * between itself and the partner (x, y with the partner's offsets) with an arc over the partner's head:
 * the partner's height (its Z offset, or the current animation frame's) plus its target Z, plus
 * (0x50 - partner top)/2 squared over (that + height^2/64). Then body_link_partner_fx_slot55 hits it. */
void body_place_at_midpoint_arc(struct Actor *self)
{
    s32 height;
    struct Actor *target;
    s32 sumX;
    s32 sumY;
    s32 partnerZ;
    s32 partnerTargetZ;
    s32 ofsZ;
    s32 midX;
    s32 clearance;

    target = self->target;
    step_motion(self);
    if (self->flags.motion.done)
    {
        play_sound(0x9C, -1);
        if (ACTOR_ACTIVE(self))
        {
            sumX = target->baseX + self->baseX;
            if (sumX < 0)
                sumX += 0xff;
            midX = ((sumX >> 8) + target->ofsX) / 2;
            sumY = target->baseY + self->baseY;
            if (sumY < 0)
                sumY += 0xff;
            place_targets(self, midX, ((sumY >> 8) + target->ofsY) / 2, 0, -1);
            partnerZ = target->posZ;
            if (partnerZ < 0)
                partnerZ += 0xff;
            partnerZ >>= 8;
            ofsZ = target->ofsZ;
            clearance = (0x50 - (partnerZ + ofsZ)) / 2;
            if (target == &target->part->body)
            {
                height = ofsZ;
            }
            else
            {
                find_frame_entry(target, 0);
                height = target->boxMaxZ;
            }
            partnerTargetZ = target->baseZ;
            if (partnerTargetZ < 0)
                partnerTargetZ += 0xff;
            height += partnerTargetZ >> 8;
            height += DIV(clearance * clearance, clearance + height * height / 0x40);
            self->arcHeight = height;
            set_motion_offsets(self, 0x500);
        }
        self->state = body_link_partner_fx_slot55;
    }
}

/* Moves the body until its motion is done, then hits its partner: releases the partner's connect bit, plays
 * sound 0x55 (play_sound queues a sound), resolves the contact and counts the hit. If the partner is
 * still showing damage, spawns a hit effect at it (0x7D for sprite anims 3, 5, 7, 9 and 11, else effect 0);
 * an active body then finishes with body_finish_object. */
void body_link_partner_fx_slot55(struct Actor *self)
{
    struct Actor *target;
    s32 hitY;
    s32 hitX;

    target = self->target;
    step_motion(self);
    if (self->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x55, -1);
        self->statusArg.bits.value = 0x19;
        self->statusExtra = 0x100;
        resolve_contact_action(self, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_FIRE | HIT_PIERCES |
                                   HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            switch (self->sprite->anim - 3)
            {
            case 0:
            case 2:
            case 4:
            case 6:
            case 8:
                hitX = target->baseX;
                if (hitX < 0)
                    hitX += 0xff;
                hitX >>= 8;
                hitX += target->ofsX;
                hitY = target->baseY;
                if (hitY < 0)
                    hitY += 0xff;
                hitY >>= 8;
                hitY += target->ofsY;
                effect_spawn_at(0x7D, hitX, hitY, 0, target);
                break;
            default:
                hitX = target->baseX;
                if (hitX < 0)
                    hitX += 0xff;
                hitX >>= 8;
                hitX += target->ofsX;
                hitY = target->baseY;
                if (hitY < 0)
                    hitY += 0xff;
                hitY >>= 8;
                hitY += target->ofsY;
                effect_spawn_at(0, hitX, hitY, 0, target);
                break;
            }
        }
        if (ACTOR_ACTIVE(self))
        {
            self->state = body_finish_object;
        }
    }
}

/* Next state after hero A's child: clears slot 0x85, and while the child and hero A are in a walking
   mode (mode & 6 of 2 or 4), hands the child to body_fx_then_place_on_partner and starts hero A's
   action 9 with effect 0x2036; then this body moves on to hero_a_place_own_target_anim10. */
void hero_a_child_next_state_anim(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *childBody;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    play_sound(0x85, -1);
    childBody = mario->child;
    if (ACTOR_ACTIVE(childBody))
    {
        childBody->state = body_fx_then_place_on_partner;
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 9, 0x2036, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_a_place_own_target_anim10;
}

/* Once hero A's animation has ended and if it can still act: drops it back onto its own place
 * (its target position plus its offsets, on the ground) starting at speed 0 with gravity 0x66, and
 * starts its action 0xA (art 0x2036). hero_a_step_scaled_fx_pose waits for the landing. */
void hero_a_place_own_target_anim10(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY, 0,
                          -1);
            set_motion_speed_aux(mario, 0, 0x66);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xA, 0x2036, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_step_scaled_fx_pose;
    }
}

/* State handler: moves hero A on its accelerating fall back to its own target (set up with
 * set_motion_speed_aux); once it has landed it plays sound 0x65, spawns effect 0x1E where it
 * stands, takes its landing pose (action 8: SPRITE_LUIGI if it has a pose, else SPRITE_MARIO) and hands over
 * to hero_pair_place_both_rebuild_alt. */
void hero_a_step_scaled_fx_pose(struct Actor *self)
{
    struct Actor *mario;
    s32 x;
    s32 y;
    s32 z;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    step_motion_scaled(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x65, -1);
        /* positions are 8.8 fixed point, rounded toward 0 */
        x = mario->posX;
        if (x < 0)
            x += 0xff;
        x >>= 8;
        y = mario->posY;
        if (y < 0)
            y += 0xff;
        y >>= 8;
        z = mario->posZ;
        if (z < 0)
            z += 0xff;
        z >>= 8;
        effect_spawn_at(0x1E, x, y, z, mario);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_LAND);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = (void(*))hero_pair_place_both_rebuild_alt;
    }
}

/* Waits for hero A's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void hero_pair_place_both_rebuild_alt(void)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        HERO_REST_AND_END(luigi);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Spawns an effect at the body's position (effect 0x3002 for sprite animations
 * 3, 5, 7, 9 and 11, effect 0 otherwise). If the body is on the field, aims its
 * motion at the partner's target point (minus 8 in X and Z), then continues
 * with body_link_partner_fx_slot9d, which moves it there. */
void body_fx_then_place_on_partner(struct Actor *self)
{
    struct Actor *target = self->target;

    switch (self->sprite->anim)
    {
    case 3:
        effect_spawn_at(0x3002, self->posX / 256, self->posY / 256, self->posZ / 256, self);
        break;
    case 5:
        effect_spawn_at(0x3002, self->posX / 256, self->posY / 256, self->posZ / 256, self);
        break;
    case 7:
        effect_spawn_at(0x3002, self->posX / 256, self->posY / 256, self->posZ / 256, self);
        break;
    case 9:
        effect_spawn_at(0x3002, self->posX / 256, self->posY / 256, self->posZ / 256, self);
        break;
    case 11:
        effect_spawn_at(0x3002, self->posX / 256, self->posY / 256, self->posZ / 256, self);
        break;
    default:
        effect_spawn_at(0, self->posX / 256, self->posY / 256, self->posZ / 256, self);
        break;
    }
    if (ACTOR_ACTIVE(self))
    {
        place_targets(self, target->baseX / 256 + target->ofsX - 8, target->baseY / 256 + target->ofsY,
                      target->baseZ / 256 + target->ofsZ - 8, -1);
        set_motion_speed_aux(self, 0x500, 0x33);
    }
    self->state = body_link_partner_fx_slot9d;
}

/*
 * Moves the body (scaled motion) towards its partner. On arrival it unlinks the partner, sets slot 0x9D,
 * resolves the contact and, if the partner is still shown, spawns an effect at the partner's target point:
 * one effect id per sprite animation 3, 5, 7, 9 and 11. When the animation ends, the body finishes.
 */
void body_link_partner_fx_slot9d(struct Actor *self)
{
    struct Actor *target;
    s32 fxY;
    s32 fxX;

    target = self->target;
    step_motion_scaled(self);
    if (self->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        play_sound(0x9D, -1);
        self->statusArg.bits.value = 0x5F;
        self->statusExtra = 0x100;
        resolve_contact_action(self, target, 0, 0,
                               HIT_MARIO | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_FIRE | HIT_PIERCES |
                                   HIT_REACHES | HIT_POISONS | HIT_POPUP_ON_BODY);
        self->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            /* effect position: the target's target (8.8 fixed point) plus its offset */
            switch (self->sprite->anim)
            {
            case 3:
                fxX = target->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += target->ofsX;
                fxY = target->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += target->ofsY;
                effect_spawn_at(0x2EAC, fxX, fxY, 0, target);
                break;
            case 5:
                fxX = target->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += target->ofsX;
                fxY = target->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += target->ofsY;
                effect_spawn_at(0x2EC5, fxX, fxY, 0, target);
                break;
            case 7:
                fxX = target->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += target->ofsX;
                fxY = target->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += target->ofsY;
                effect_spawn_at(0x2EE3, fxX, fxY, 0, target);
                break;
            case 9:
                fxX = target->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += target->ofsX;
                fxY = target->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += target->ofsY;
                effect_spawn_at(0x2F01, fxX, fxY, 0, target);
                break;
            case 11:
                fxX = target->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += target->ofsX;
                fxY = target->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += target->ofsY;
                effect_spawn_at(0x2F1F, fxX, fxY, 0, target);
                break;
            default:
                fxX = target->baseX;
                if (fxX < 0)
                    fxX += 0xff;
                fxX >>= 8;
                fxX += target->ofsX;
                fxY = target->baseY;
                if (fxY < 0)
                    fxY += 0xff;
                fxY >>= 8;
                fxY += target->ofsY;
                effect_spawn_at(0, fxX, fxY, 0, target);
                break;
            }
        }
        if (ACTOR_ACTIVE(self))
        {
            self->state = body_finish_object;
        }
    }
}

/* Releases a body object once it has finished (tail-calls obj_release). */
void body_finish_object(struct Actor *self)
{
    obj_release(self);
}

/* Releases the child object of hero A (the state hero A's step sets when its child should go). */
void hero_a_child_remove(struct Actor *self)
{
    obj_release(gWorld->slots[SLOT_MARIO]->body.child);
}

/* Advances the body's motion. Once that motion has finished, clears the body's state so nothing else runs for
 * it. */
void body_advance_end_if_active(struct Actor *self)
{
    state_stack_advance_progress(self);
    if (self->flags.motion.done)
    {
        self->state = NULL;
    }
}

/* Once the body's sprite has finished its animation (SPRITE_ANIM_DONE), starts the next
 * animation, clears the sprite's mode bits and returns the body to state 0. */
void body_anim_next_then_end(struct Actor *self)
{
    struct Sprite *sprite;

    sprite = self->sprite;
    if (sprite->flags.bits.animDone)
    {
        sprite_set_action(self, sprite->anim + 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = NULL;
    }
}

/* Keeps stepping the body while it is more than 0x800 units from hero A's x, or is behind hero A
   and still beyond 0x800 in x; once it has come within range, it blends into hero_body_blend_to_a. */
void body_step_if_near_hero_a(struct Actor *self)
{
    struct Actor *mario;
    s32 ax;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    ax = mario->posX;
    if (self->posX < ax - 0x800 || (mario->posZ + (mario->ofsZ << 8) < self->posZ && ax + 0x800 < self->posX))
    {
        step_motion(self);
        return;
    }
    play_sound(0x9C, -1);
    self->state = hero_body_blend_to_a;
}

/* Once hero B's animation has finished, frees hero A's child object, clears slot 0x38, and
 * (when hero B is drawn) starts its stand action 0x2009 in sprite mode 1, then waits in
 * hero_pair_place_both_finish_sprite_alt. */
void hero_b_finish_child_anim9(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        obj_release(mario->child);
        play_sound(0x38, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0x2009, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_place_both_finish_sprite_alt;
    }
}

/* Waits for hero B's animation to finish: then releases hero A's child, clears slot 0x38, sets B's
 * sprite to action 0x2009 if B is drawn, and moves this body on to hero_pair_place_both_finish_sprite. */
void hero_b_finish_child_anim9_alt(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        obj_release(mario->child);
        play_sound(0x38, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            sprite_set_action(luigi, 0, 0x2009, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_place_both_finish_sprite;
    }
}

/* Hero A's step once its flag 0x20 is set: when it is in a hold or release mode (mode & 6 is 2 or 4), resets
 * its sprite to action 0 with no image override, clears the mirror flip and the sprite mode, then hands
 * this body over to hero_a_step16_when_b_idle. */
void hero_a_anim_reset_mirror(struct Actor *self)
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
        self->state = hero_a_step16_when_b_idle;
    }
}
