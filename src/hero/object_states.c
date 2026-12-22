/* Hero B's object-link states: the timed partner place, the walk back home, and its hits and
 * knock-backs on linked objects. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "actor/owner_moves.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

// Sets the top two bits of the world's mode byte, then (when hero A is in mode 2 or 4) sends
// hero A 30 px back from its target point at speed 0x300 in its idle pose, facing right, and
// lets it finish its turn. Hero B copies positions next (hero_b_copy_pos).
void hero_a_mode_place_finish(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, mario->baseX / 0x100 + mario->ofsX - 0x1E, mario->baseY / 0x100 + mario->ofsY, 0,
                      -1);
        set_motion_start(mario, 0x300);
    }
    if (ACTOR_ACTIVE(mario))
    {
        HERO_SET_REST(mario);
        /* face by its span: mirrored unless span.a < span.b */
        mario->sprite->oam.bits.flipX = PATH_GOES_LEFT(mario);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    mario->sprite->oam.bits.flipX = 0;
    if (ACTOR_ACTIVE(mario))
    {
        HERO_END_ACTION(mario);
    }
    self->state = hero_b_copy_pos;
}

/* Waits until hero A has finished its turn (no state left). Then plays sound 0x2E, starts hero B's
   timed progress over 32 frames and hero A's action 0x2024 (each only if that hero can still act),
   and moves on to hero_b_step_window_d72e4. */
void hero_b_start_step32_then_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->motionStart = DIV(PATH_END, 0x20);
            luigi->progress = 0; /* 0 */
            luigi->flags.bits.absTarget = 0;
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_window_d72e4;
    }
}

/* Hero B steps through the window: frame and layer values when the progress passes the first mark,
   a body part and pose for hero A on the A key, the timer mode at the end of the step, then the
   next state. */
void hero_b_step_window_d72e4(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 mark;
    s32 full;
    s32 rate;
    s32 lead14;
    s32 lead12;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    mark = 0x4000;
    full = PATH_END;
    state_stack_advance_progress(luigi);
    rate = luigi->motionStart;
    lead14 = mark - rate * 14;
    mark -= rate * 12;
    lead12 = mark;

    if (luigi->progress < full)
    {
        luigi->flags.bits.absTarget = 0;
    }
    /* The marks before the end of the step only count while no timer mode is set. */
    do
    {
        if (TIMING_RESULT(luigi) != TIMING_PENDING)
            break;

        if (step_reached(luigi, lead14))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_30(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(luigi, mark, full))
        {
            set_body_part(mario, 1, -8, -0x24, 0);
            if ((gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(1, mario, 0x2E, -8);
                obj_free_parts(mario);
                press_mark_a_done();
                if (!press_b_open())
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(luigi, TIMING_HIT);
            }
        }
    } while (0);

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        if (step_reached(luigi, full))
        {
            press_mark_a_done();
            SET_TIMING_RESULT(luigi, TIMING_MISSED);
            body_speed_reset(mario, luigi, target);
            display_flush();
            obj_free_parts(mario);
        }
        else if (luigi->progress <= full)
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
                    body_set_pose(6, mario, 0x2E, -8);
                }
            }
        }
    }
    tmode = TIMING_RESULT(luigi);
    if (tmode != TIMING_PENDING && step_in_window(luigi, lead12, full) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_pair_spawn_fx_anim_next);
        return;
    }

    if (step_reached(luigi, mark) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 1, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }

    if (!luigi->flags.motion.done)
        return;

    play_sound(0xAF, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 3, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 6);
    }
    self->state = hero_b_active_place_at_partner;
}

/* Advances hero B's state-stack progress. When its motion ends: plays sound slot 0x11F, hero B (if on
 * the field) and its child take action 0xE, and hero B walks to 10 px left of the partner's target
 * point (plus the partner's offset) at speed 0x300; then the child-carrying step follows. */
void hero_b_active_place_at_partner(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x11F, -1);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xE, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 0xE, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 10,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            set_motion_start(luigi, 0x300);
        }
        self->state = hero_b_link_partner_child_fx;
    }
}

// State step for hero B carrying its child object: the child follows hero B while it moves. When the
// motion ends it releases the child, resolves the contact with the partner, spawns effect 0x6C4 on
// the partner if it is still showing (or flag bit 1 of +0x111), and both switch to action 0xF.
void hero_b_link_partner_child_fx(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;
    s32 y;

    step_motion(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        obj_release(luigi->child);
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0xE6;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6C4, x, y, 0, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xF, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 0xF, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_sprite_active_start_step16;
    }
}

/* Once hero B's sprite animation is done: if hero B is shown and can be animated, restart its
 * motion (rate and progress) and clear the progress-done flag. Then the state moves on to
 * hero_pair_active_place_a_finish. */
void hero_b_sprite_active_start_step16(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];

    if (luigiPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 0x10);
        }
        self->state = hero_pair_active_place_a_finish;
    }
}

/* Advances hero B's state-stack progress. When its motion ends: plays sound slot 0x53, and each
   hero in turn (A, then B) walks back to its home spot (its data's target, in 1/256 pixels), takes
   its idle action facing along its span, and clears its state to enter the finish rebuild. */
void hero_pair_active_place_a_finish(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);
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

/* Pair-move step: spawns effect 0x2FE6 at body's position (in pixels), hero A (if on the field)
   takes action 2 (animation 0x2024) and hero B action 0xC (0x2066), both with sprite mode 1, and
   B's child takes action 0xC (0x2095). The child's sprite mode then ends up 1 either way (the game
   writes it even when B has no child). hero_b_sprite_idle_start_step10 follows. */
void hero_pair_spawn_fx_anim_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(0x2FE6, POS_PX(self), self);
    /* mode bits 1-2 are 2 or 4 while the self is on the field */
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 2, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xC, 0x2066, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 0xC, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    self->state = hero_b_sprite_idle_start_step10;
}

/* Once hero A's animation finishes: hero A goes back to its unmirrored idle action (0), hero B
 * starts a 10-frame progress run (rate 0x4000 / 10), and hero_b_active_partner_anim_place takes over. */
void hero_b_sprite_idle_start_step10(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0xFFFFFFFF, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 10);
        }
        self->state = hero_b_active_partner_anim_place;
    }
}

/* Pair-move state: advances hero B's motion. When it ends: plays sound slot 0x41, hero B (if on the field)
 * and its child take action 0xD, hero B walks to the partner's target spot plus its offsets (in pixels) at
 * speed 0x300, the low 12 bits of B's timer are cleared and hero_b_step_d8164 takes over. */
void hero_b_active_partner_anim_place(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 x;
    s32 y;

    state_stack_advance_progress(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x41, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xD, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 0xD, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            x = target->baseX / 0x100;
            x += target->ofsX;
            y = target->baseY / 0x100;
            y += target->ofsY;
            place_targets(luigi, x, y, 0, -1);
            set_motion_start(luigi, 0x300);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_d8164;
    }
}

/* Hero B steps: its chain follows its position, frame and layer values at the marks around the
   end of the step, a body part and pose on the B key, then the link states for both heroes. */
void hero_b_step_d8164(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    struct Actor *child;
    s32 stepEnd;
    s32 stepStart;
    s32 rate;
    s32 lead;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    stepStart = PATH_END;
    step_motion(luigi);
    child = luigi->child;
    child->posX = luigi->posX;
    child->posY = luigi->posY;
    child->posZ = luigi->posZ;
    rate = luigi->motionStart;
    lead = stepEnd - (rate << 2);
    stepEnd += rate * 10;

    if (luigi->progress < stepEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead, 25, mario, luigi, target);
        PRESS_WINDOW(luigi, stepStart, stepEnd, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepEnd, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_unlink_a);
        return;
    }

    if (!luigi->flags.motion.done)
        return;

    play_sound(0x9B, -1);
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = hero_b_link_a;
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0x12, 0x2066, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 0x12, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 8);
    }
    target->work.partner.joined = 1;
    self->state = hero_b_partner_place_height;
}

/* sprite_set_action arguments for a hero standing still, without and with a pose. */
extern u8 gRoom149Layer0[];

/*
 * Hero B state: advances B's progress and, once obj's owner has a partner and B has risen above the
 * owner's base height (progress * B's height offset), links the owner (hero_b_link_a). When B's
 * motion is done, B jumps in an arc 0x20 high (speed 0x600) to the owner's base spot plus its
 * offsets (24 pixels to the left), B and its child take action 0x13 (0x2066 and 0x2095) and obj
 * moves on to hero_b_follow_child_pos_then_next.
 */
void hero_b_partner_place_height(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
    {
        target->state = hero_b_link_a;
    }
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 24,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            luigi->arcHeight = 0x20; /* arc height */
            set_motion_offsets(luigi, 0x600);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0x13, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 0x13, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_follow_child_pos_then_next;
    }
}

/*
 * Hero B state: steps B's jump while carrying its child along (the child takes B's position).
 * Once obj's owner has a partner and B is above the owner's base height, links the owner
 * (hero_b_link_a). When the jump has landed, plays sound 0x65, B takes action 0 (0x2005) and
 * obj moves on to hero_pair_active_finish_both.
 */
void hero_b_follow_child_pos_then_next(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (target->work.partner.joined != 0 && target->baseZ < luigi->posZ + luigi->ofsZ && ACTOR_ACTIVE(target))
    {
        target->state = hero_b_link_a;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x65, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2005, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_active_finish_both;
    }
}

/*
 * Hero pair state: once hero B's pose has finished, releases B's child, clears slot 0x53 and, for hero A and
 * then hero B (each only in mode 2 or 4), sends the hero to its part's target position (8.8 fixed point,
 * speed 0x400), sets the standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a slot), faces
 * it along the two halves of its targetX word, clears its pose mode and hands it to enter_finish_rebuild.
 */
void hero_pair_active_finish_both(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    s16 *facing;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        obj_release(luigi->child);
        play_sound(0x53, -1);

        /* hero A */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            mario->sprite->oam.bits.flipX = (facing = (s16 *)&mario->targetX)[0] >= facing[1];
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
            luigi->sprite->oam.bits.flipX = (facing = (s16 *)&luigi->targetX)[0] >= facing[1];
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Hero B's hit lands on obj: unless obj's actor can't be knocked back, marks its part as hit by B
 * and knocked back, resolves the hit (kind 0x46, value 0xCC), counts it on B and, while the actor
 * is still alive or knocked back, spawns effect 0x6C4 at it. Then the actor's root part (obj, or
 * for a multi-part actor the part flagged as root, which takes obj's motion speed) jumps back to
 * its target position in an arc 0x30 above it and stops in obj_stop_b. */
void hero_b_link_a(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;
    struct ActorPart *head;

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        self->state = NULL;
        return;
    }
    self->part->battleFlags.bits.bit3 = 1;
    self->part->battleFlags.bits.staysUp = 1;
    luigiPart->body.statusArg.bits.value = 0x46;
    luigiPart->body.statusExtra = 0xCC;
    resolve_contact_action(luigi, self, 0, 0,
                           HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_THUNDER | HIT_PIERCES |
                               HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
    luigi->count++;
    head = self->part;
    if (head->hp > 0 || head->battleFlags.bits.staysUp)
    {
        s32 x = self->baseX / 0x100 + self->ofsX;
        s32 y = self->baseY / 0x100 + self->ofsY;
        effect_spawn_at(0x6C4, x, y, 0, self);
    }
    self->work.partner.joined = 0;
    head = self->part;
    if (head->link != NULL)
    {
        struct ActorPart *root;
        self->state = NULL;
        root = head;
        while (!root->template->status.bits.mainPart)
        {
            root = root->link;
        }
        self = &root->body;
        root->body.motionSpeed = hitObj->motionSpeed;
    }
    self->target = hitObj;
    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        place_targets(self, HOME_PX(part), -1);
        self->arcHeight = self->part->homeZ / 0x100 + 0x30;
        set_motion_offsets(self, 0x600);
    }
    self->state = obj_stop_b;
}

/* Ends hero B's link with the actor obj is attached to: plays sound 0x15E, releases B's child object,
   switches the owner (while active) to hero_b_link_b, spawns effect 0x6AF at B, clears B's tag and
   counter bytes, starts action 0x10 on B (0x2066) and its child (0x2095), and moves on to
   hero_b_active_a. */
void hero_b_unlink_a(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(0x15E, -1);
    obj_release(luigi->child);
    if (ACTOR_ACTIVE(target))
    {
        target->state = hero_b_link_b;
    }
    effect_spawn_at(0x6AF, POS_PX(luigi), luigi);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0x10, 0x2066, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 0x10, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_b_active_a;
}

/*
 * Hero B state: once B's pose animation has played out, B (while active) and its child take
 * action 0x11 (0x2066 and 0x2095), B jumps in an arc 0x30 high (speed 0x600) to its own base
 * spot plus its offsets (24 pixels to the left), and obj moves on to hero_b_flagged_a.
 */
void hero_b_active_a(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    u16 arcHeight;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0x11, 0x2066, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 0x11, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 24, luigi->baseY / 0x100 + luigi->ofsY,
                          0, -1);
            arcHeight = 0x30;
            luigi->arcHeight = arcHeight;
            set_motion_offsets(luigi, 0x600);
        }
        self->state = hero_b_flagged_a;
    }
}

/*
 * Hero B state: moves B along its jump (from hero_b_active_a). Once it has landed, plays sound
 * 0x2E and spawns effect 0x1E at B, gives B (while active) action 8 (SPRITE_MARIO, or SPRITE_LUIGI for the
 * other hero's sprite set), turns it to face the other way (pose bit 6), and moves obj on to
 * heroes_step.
 */
void hero_b_flagged_a(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_LAND);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->sprite->oam.bits.flipX = 1;
        self->state = heroes_step;
    }
}

/*
 * Hero pair state: once hero B's pose animation has played out, plays sound 0x53 and sends hero A
 * and then hero B (each only while active) to the rest position in its part (8.8 fixed point, speed
 * 0x400), gives it the standing action, faces it along its move, clears its pose mode and hands it
 * to enter_finish_rebuild.
 */
void heroes_step(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    s16 *span;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);

        /* hero A */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_REST(mario);
            /* mirror unless the move goes right (low half of targetX = start x, high half = target x) */
            mario->sprite->oam.bits.flipX = (span = (s16 *)&mario->targetX)[0] >= span[1];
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
            luigi->sprite->oam.bits.flipX = (span = (s16 *)&luigi->targetX)[0] >= span[1];
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
    }
}

/* Hero B's second hit on target: resolves the hit (kind 0x48, value 0xF3), counts it and
   spawns the hit effect. Unless the target can't be knocked back, its root part is then
   knocked back home in an arc, and obj_stop_a waits for it to land. */
void hero_b_link_b(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *hitObj = self;
    struct ActorPart *part;
    struct ActorPart *head;

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        luigiPart->body.statusArg.bits.value = 0x48;
        luigiPart->body.statusExtra = 0xF3;
        resolve_contact_action(luigi, self, 0, 0,
                               HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER |
                                   HIT_PIERCES | HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
        luigi->count++;
        head = self->part;
        if (head->hp > 0 || head->battleFlags.bits.staysUp)
        {
            s32 x = self->baseX / 0x100 + self->ofsX;
            s32 y = self->baseY / 0x100 + self->ofsY;
            effect_spawn_at(0x6C4, x, y, 0, self);
        }
        self->state = NULL;
        return;
    }
    self->part->battleFlags.bits.staysUp = 1;
    luigiPart->body.statusArg.bits.value = 0x48;
    luigiPart->body.statusExtra = 0xF3;
    resolve_contact_action(luigi, self, 0, 0,
                           HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(6) | HIT_THUNDER | HIT_PIERCES |
                               HIT_REACHES | HIT_LOWERS_POW | HIT_POPUP_ON_GROUND);
    luigi->count++;
    head = self->part;
    if (head->hp > 0 || head->battleFlags.bits.staysUp)
    {
        s32 x = self->baseX / 0x100 + self->ofsX;
        s32 y = self->baseY / 0x100 + self->ofsY;
        effect_spawn_at(0x6C4, x, y, 0, self);
    }

    /* A multi-part actor moves as a whole: knock back its root part instead. */
    if (self->part->link != NULL)
    {
        struct ActorPart *walk;
        self->state = NULL;
        walk = self->part;
        while (!walk->template->status.bits.mainPart)
        {
            walk = walk->link;
        }
        self = &walk->body;
        walk->body.motionSpeed = hitObj->motionSpeed;
    }
    self->target = hitObj;
    if (ACTOR_ACTIVE(self))
    {
        part = self->part;
        place_targets(self, HOME_PX(part), -1);
        self->arcHeight = self->part->homeZ / 0x100 + 0x40;
        set_motion_offsets(self, 0x580);
    }
    self->state = obj_stop_a;
}

/* Steps a knocked-back part as it lands home (see hero_b_link_b). When its flag 0x20 is set, it
 * clears slot 0x2E and its state, then frees its owner's part from the knockback (staysUp):
 * the owner stops if the part is finished (hp == 0), otherwise only the owner's state is reset. */
void obj_stop_a(struct Actor *self)
{
    struct Actor *target = self->target;
    step_motion(self);
    if (self->flags.motion.done)
    {
        play_sound(0x2E, -1);
        self->state = NULL;
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
        {
            obj_stop(target);
        }
        else
        {
            target->state = NULL;
        }
    }
}

/* Steps the object's motion. When its flag 0x20 is set (it has finished), clears slot 0x2E, drops
 * its state, clears bit 1 of its owner's part, and stops the owner, or only resets the owner's
 * state when the part's flag 0xF6 is set. */
void obj_stop_b(struct Actor *self)
{
    struct Actor *target = self->target;

    step_motion(self);
    if (self->flags.motion.done)
    {
        play_sound(0x2E, -1);
        self->state = NULL;
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
        {
            obj_stop(target);
        }
        else
        {
            target->state = NULL;
        }
    }
}
