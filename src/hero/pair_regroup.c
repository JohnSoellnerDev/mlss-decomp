/* Pair regroup after a pair action, and the partner roulette where hero A picks a partner. */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_regroup.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "hero/hero_inline.h"
#include "hero/body_steps.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "hero/body_speed.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "actor/actor_inline.h"

/* Step 16 of hero A, once hero B is idle: if A is in one of its two walking modes (mode & 6 is 2 or 4)
   it restarts its move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; then this body
   moves on to hero_a_active_anims. */
void hero_a_step_16_b_idle(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0x10);
        }
        self->state = hero_a_active_anims;
    }
}

// Steps hero A's motion; once it has finished, plays sound slot 0x65 and starts each hero in play
// on action 0 (A: 0x2032, B: 0x2061) with sprite mode 1, then goes on to hero_b_place_from_a.
void hero_a_active_anims(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x65, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_place_from_a;
    }
}

// Once hero B's animation ends: if B is in play, it moves (speed 0x200) to 12 px right of hero A's
// target (A's sprite offsets added); then B's timed-press result is cleared and the body goes on
// to hero_b_step_end_d354.
void hero_b_place_from_a(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            place_targets(luigi, mario->baseX / 0x100 + mario->ofsX + 0xC, mario->baseY / 0x100 + mario->ofsY,
                          mario->baseZ / 0x100, -1);
            set_motion_start(luigi, 0x200);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_end_d354;
    }
}

/* Hero B's jump with a timed press of A: seven frames before the landing the game slows down
   (with WORLD_SLOW_TIMING) and the prompt appears; from six frames before to four after it the
   A icon shows over hero A and A is a hit. Any press outside that window, B, or no press at all
   is a miss. A hit regroups the pair at the landing; after a miss hero B moves on to the
   tracked object. */
void hero_b_step_end_d354(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 windowEnd;
    s32 landing;
    s32 rate;
    s32 promptStart;
    s32 windowStart;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    windowEnd = PATH_END;
    landing = PATH_END;
    step_motion(luigi);
    rate = luigi->motionStart;
    promptStart = windowEnd + rate * -7;
    windowStart = windowEnd - rate * 6;
    windowEnd += rate << 2;

    if (luigi->progress < windowEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if ((TIMING_RESULT(luigi) & 0xF) == TIMING_PENDING)
    {
        if (step_reached(luigi, promptStart))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_40(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(luigi, windowStart, windowEnd))
        {
            set_body_part(mario, 1, 0, -0x28, 2);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                body_set_pose(3, mario, 0x18, -0x18);
                SET_TIMING_RESULT(luigi, TIMING_HIT);
            }
        }

        if ((TIMING_RESULT(luigi) & 0xF) == TIMING_PENDING)
        {
            /* the window has passed without a press */
            if (step_reached(luigi, windowEnd))
            {
                press_mark_a_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_100(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                display_flush();
                obj_free_parts(mario);
            }
            else if (luigi->progress <= windowEnd)
            {
                /* a press too early, or B */
                if ((gSys.keys[1].pressed & A_BUTTON) != 0 ||
                    (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                {
                    press_mark_a_done();
                    if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                    {
                        SET_TIMING_RESULT(luigi, TIMING_MISSED);
                        if (gWorld->brosFlags.bits.slowPress)
                            body_speed_100(mario, luigi, target);
                        else
                            body_speed_100(mario, luigi, target);
                        display_flush();
                        obj_free_parts(mario);
                        body_set_pose(6, mario, 0x18, -0x18);
                    }
                }
            }
        }
    }
    result = TIMING_RESULT(luigi) & 0xF;
    if (result != TIMING_PENDING && step_in_window(luigi, landing, windowEnd) && result > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, pair_regroup);
        return;
    }

    if (!luigi->flags.motion.done)
        return;

    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 6, 0x2032, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 7, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_b_follow_tracked_object;
}

/* Waits for hero B's animation to finish, then moves B 16 px left, starts animation 0x2061 on it and sends
   it toward 24 px left of the tracked object's last position (at its sprite's y offset, 40 px up), then
   continues in hero_b_enter_side. */
void hero_b_follow_tracked_object(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 x;
    u16 height;

    if (luigi->sprite->flags.bits.animDone)
    {
        s32 moved = luigi->posX - 0x1000;
        luigi->posX = moved;
        luigi->baseX = moved;
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 8, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            s32 spriteOfsY = luigi->sprite->y;
            x = obj_last_x(tracked_obj()) - 0x18;
            place_targets(luigi, x, obj_last_y(tracked_obj()) + spriteOfsY, 0, -1);
            height = 0x28;
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x600);
        }
        self->state = hero_b_enter_side;
    }
}

/*
 * Starts hero B's move at its target (body->partner). A target more than 45 px to B's left is out
 * of reach: B only steps 30 px left of its own point (place = 1). Otherwise B moves to the target's
 * point (place = 0). The motion (height 0x28, offsets 0x600) only starts when B stands on the field
 * (mode 2 or 4). Then hero_b_join_partner waits for it.
 */
void hero_b_place_beside_partner(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    if ((target->posX - luigi->posX) / 0x10 < -0x2D0)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 0x1E,
                          luigi->baseY / 0x100 + luigi->ofsY, 0, -1);
            {
                u16 height = 0x28;
                luigiPart->body.arcHeight = height;
            }
            set_motion_offsets(luigi, 0x600);
        }
        luigi->work.vars[0] = 1;
    }
    else
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          target->baseZ / 0x100 + target->ofsZ, -1);
            {
                u16 height = 0x28;
                luigiPart->body.arcHeight = height;
            }
            set_motion_offsets(luigi, 0x600);
        }
        luigi->work.vars[0] = 0;
    }
    self->state = hero_b_join_partner;
}

/*
 * Hero B's state while it moves at its target (body->partner), set up by hero_b_place_beside_partner. Once
 * B's motion is done: if the target was out of reach (place != 0), effect 0x2FF9 and a retry (when this body
 * stands on the field); otherwise B hits: resolve_contact_action applies the attack, a target that survives
 * (hp left, or staysUp) gets effect 0x6E3, and B bounces off (action 0x2005, mirrored) into
 * hero_b_set_fall_timers.
 */
void hero_b_join_partner(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;
    struct ActorPart *targetData;
    u32 result;

    step_motion(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (luigi->work.vars[0] != 0)
        {
            effect_spawn_at(0x2FF9, POS_PX(luigi), luigi);
            play_sound(0x30, -1);
            if (ACTOR_ACTIVE(self))
            {
                self->state = hero_b_place_beside_partner;
            }
        }
        else
        {
            play_sound(0x63, -1);
            luigiPart->body.statusArg.bits.value = 0;
            luigi->statusExtra = 0x100;
            result = resolve_contact_action(luigi, target, 0, 0,
                                            HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND |
                                                HIT_STEP(0) | HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
            luigi->count++;
            if (result == 1)
            {
                obj_slot_update(luigi);
            }
            else
            {
                targetData = target->part;
                if (targetData->hp > 0 || targetData->battleFlags.bits.staysUp)
                {
                    s32 x = target->baseX / 0x100 + target->ofsX;
                    s32 y = target->baseY / 0x100 + target->ofsY;
                    s32 z = target->baseZ / 0x100 + target->ofsZ;
                    effect_spawn_at(0x6E3, x, y, z, target);
                }
                if (ACTOR_ACTIVE(luigi))
                {
                    sprite_set_action(luigi, 0, 0x2005, 0);
                    luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                }
                luigi->sprite->oam.bits.flipX = 1;
                self->state = hero_b_set_fall_timers;
            }
        }
    }
}

/* Hero B bounces back off its target, set up by hero_b_set_fall_timers (both speeds 4 px):
   each frame its x speed shrinks to 0xDE/0x100 of itself and gravity takes 0.5 px off its upward
   speed. Once it has sunk 4 px below the ground it lands: sound 0x47, height and speeds cleared,
   the motion rate reset (when B stands on the field, mode 2 or 4), and the pair action goes on to
   pair_finish_and_rebuild. */
void hero_b_fall_and_land(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->u.dx = (luigi->u.dx * 0xDE) / 0x100;
    luigi->dh -= 0x80;
    luigi->posX += luigi->u.dx;
    luigi->posZ += luigi->dh;
    if (luigi->posZ <= -0x400)
    {
        play_sound(0x47, -1);
        luigi->u.dx = 0;
        luigi->dh = 0;
        luigi->posZ = 0;
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 8);
        }
        self->state = pair_finish_and_rebuild;
    }
}

// Last state of the pair action, after hero B has fallen and landed: once B's motion is done, each hero that
// stands on the field (mode 2 or 4), B first, walks back to its own target position, plays the standing
// action (animation SPRITE_MARIO_REST without a pose, else SPRITE_LUIGI_REST) facing along its span (mirrored
// when span.a >= span.b), and leaves the pair action through enter_finish_rebuild.
void pair_finish_and_rebuild(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        luigi->posZ = 0;
        play_sound(0x53, -1);

        // Hero B.
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        HERO_REST_AND_END(luigi);

        // Hero A.
        HERO_RETURN_HOME(mario, 0x400);
    }
}

static inline void copy_pose_offsets(struct Actor *src, struct Actor *dst)
{
    dst->posX = src->posX + (((s8 *)src->part->setup)[4] << 8);
    dst->posY = src->posY + (((s8 *)src->part->setup)[5] << 8);
    dst->posZ = src->posZ + (((s8 *)src->part->setup)[6] << 8) - 0xC00;
}

/* Regroups the heroes after a pair action: puts hero B where hero A's target is, resets the frame of every
 * hero in the chain and of every linked object, rebuilds the place order of the party slots, and starts
 * the pair's action on hero A. */
void pair_regroup(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *node;
    struct Actor *entry;
    struct Actor *spawned;
    struct Actor *slot;
    u32 lastPlace;
    u32 place;

    effect_spawn_at(0x2FBA, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100 + 8, mario);
    luigi->posX = mario->baseX;
    luigi->posY = mario->baseY;
    luigi->posZ = mario->baseZ;
    luigi->drawDepth = mario->drawDepth - 1;
    if (gWorld->brosFlags.bits.slowPress)
    {
        for (node = mario; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = luigi; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = target; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (entry = gWorld->layers; entry != NULL; entry = entry->next)
        {
            if (entry->sprite != NULL)
                entry->sprite->animSpeed = 0x10;
        }
    }
    else
    {
        for (node = mario; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = luigi; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = target; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (entry = gWorld->layers; entry != NULL; entry = entry->next)
        {
            if (entry->sprite != NULL)
                entry->sprite->animSpeed = 0x10;
        }
    }
    spawned = obj_spawn_linked(mario, 0, NULL);
    spawned->flags.bits.noShadow = 1;
    spawned->flags.bits.ownDepth = 1;
    lastPlace = target->part->slot;
    place = lastPlace;
    mario->work.queue.next = lastPlace;
    mario->work.queue.turns = 0;
    for (;;)
    {
        if (++place == 6)
            place = 0;
        if (place == target->part->slot)
            break;
        slot = &gWorld->slots[place]->body;
        slot->work.queue.next = -2;
        if (slot->mode.bits.side == SIDE_ENEMY && !slot->part->attackFlags.bits.untargetable)
        {
            gWorld->slots[lastPlace]->body.work.queue.next = place;
            lastPlace = place;
            mario->work.queue.turns++;
        }
    }
    gWorld->slots[lastPlace]->body.work.queue.next = -1;
    play_sound(0x116, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 2, 0x2032, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 2, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    luigi->work.queue.next = mario->work.queue.next;
    luigi->work.queue.turns = 1;
    luigi->work.queue.raised = 1;
    luigi->work.queue.height = 0x1400;
    mario->target = &gWorld->slots[luigi->work.queue.next]->body;
    copy_pose_offsets(mario->target, mario->child);
    sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 0 : 2, 0x2093, 0);
    mario->child->sprite->depth = find_lowest_order_pose(mario->child)->depth - 2;
    self->state = pair_action_a_start;
}

/*
 * First, slowest round of the partner roulette: the cursor blinks from slot to
 * slot (30 frames dark, 20 lit). Letting go of A stops it (on the lit slot, or a
 * miss when it's dark); after two laps both heroes take their next pose and the
 * faster round, pair_action_a_hold, takes over.
 */
void pair_action_a_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    s32 remaining;
    s32 nextRemaining;
    s32 *cursorTimer;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts(mario);
        if (luigi->work.queue.raised != 0)
        {
            body_set_pose(6, mario, 0x16, -0x28);
            if (ACTOR_ACTIVE(self))
                self->state = pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, mario, 0x16, -0x28);
        if (ACTOR_ACTIVE(self))
            self->state = pair_action_b_follow_partner;
        return;
    }

    cursorTimer = &luigiPart->body.work.queue.height;
    remaining = *cursorTimer;
    nextRemaining = gWorld->brosFlags.bits.slowPress ? remaining - 0xCC : remaining - 0x100;
    *cursorTimer = nextRemaining;
    if (luigi->work.queue.height > 0)
        return;

    /* blink off */
    if (luigi->work.queue.raised != 0)
    {
        luigi->work.queue.raised = 0;
        luigi->work.queue.height = 0x1E00;
        sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    luigi->work.queue.raised = 1;
    luigi->work.queue.height = 0x1400;
    sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 0 : 2, 0x2093, 0);
    luigi->work.queue.next = gWorld->slots[luigi->work.queue.next]->body.work.queue.next;
    if (luigi->work.queue.next == -1)
    {
        luigi->work.queue.turns--;
        luigi->work.queue.next = mario->work.queue.next;
    }
    mario->target = &gWorld->slots[luigi->work.queue.next]->body;
    copy_pose_offsets(mario->target, mario->child);
    mario->child->sprite->depth = find_lowest_order_pose(mario->child)->depth - 2;
    if (luigi->work.queue.turns > 0)
        return;

    /* out of laps: next pose for both heroes, then the faster round */
    play_sound(0x116, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 3, 0x2032, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 3, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    luigi->work.queue.turns = 2;
    luigi->work.queue.height = 0xF00;
    self->state = pair_action_a_hold;
}

/* Pair action while hero A is the leader: releasing A drops both heroes into their poses and
   hands the body to the next pair state. While A is held, hero B's countdown timer runs down;
   each time it expires, B toggles between waiting and stepping to the next partner slot, and
   once B's counter runs out both heroes take their poses and the body moves to pair_action_pick_partner. */
void pair_action_a_hold(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    s32 timer;
    s32 nextTimer;
    s32 *cursorTimer;
    s8 poseKind;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts(mario);
        if (luigi->work.queue.raised != 0)
        {
            body_set_pose(6, mario, 0x16, -0x28);
            if (ACTOR_ACTIVE(self))
                self->state = pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, mario, 0x16, -0x28);
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_to_partner_slow;
        return;
    }

    cursorTimer = &luigiPart->body.work.queue.height;
    timer = *cursorTimer;
    nextTimer = gWorld->brosFlags.bits.slowPress ? timer - 0xCC : timer - 0x100;
    *cursorTimer = nextTimer;
    if (luigi->work.queue.height > 0)
        return;

    if (luigi->work.queue.raised != 0)
    {
        luigi->work.queue.raised = 0;
        luigi->work.queue.height = 0x1400;
        sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 1 : 3, 0x2093, 0);
        return;
    }

    luigi->work.queue.raised = 1;
    luigi->work.queue.height = 0xF00;
    sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 0 : 2, 0x2093, 0);
    luigi->work.queue.next = gWorld->slots[luigi->work.queue.next]->body.work.queue.next;
    if (luigi->work.queue.next == -1)
    {
        luigi->work.queue.turns--;
        luigi->work.queue.next = mario->work.queue.next;
    }
    mario->target = &gWorld->slots[luigi->work.queue.next]->body;
    copy_pose_offsets(mario->target, mario->child);
    mario->child->sprite->depth = find_lowest_order_pose(mario->child)->depth - 2;
    if (luigi->work.queue.turns > 0)
        return;

    play_sound(0x116, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 4, 0x2032, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    poseKind = luigi->mode.byte & MODE_SIDE;
    if (poseKind == 2 || poseKind == 4)
    {
        sprite_set_action(luigi, 4, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    mario->drawDepth = luigi->drawDepth - 1;
    luigi->work.queue.turns = 5;
    luigi->work.queue.height = 0x700;
    self->state = pair_action_pick_partner;
}

/*
 * Last, slowest round of the partner roulette: the cursor blinks from slot to
 * slot. Letting go of A stops it (on the lit slot, or a miss when it's dark);
 * if A is held through every lap, a random occupied slot becomes the partner.
 */
void pair_action_pick_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    s32 remaining;
    s32 nextRemaining;
    s32 *cursorTimer;
    s32 occupied;
    s32 i;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts(mario);
        if (luigi->work.queue.raised != 0)
        {
            body_set_pose(6, mario, 0x16, -0x28);
            if (ACTOR_ACTIVE(self))
                self->state = pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, mario, 0x16, -0x28);
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_to_partner_fast;
        return;
    }

    cursorTimer = &luigiPart->body.work.queue.height;
    remaining = *cursorTimer;
    nextRemaining = gWorld->brosFlags.bits.slowPress ? remaining - 0xCC : remaining - 0x100;
    *cursorTimer = nextRemaining;
    if (luigi->work.queue.height > 0)
        return;

    /* blink off */
    if (luigi->work.queue.raised != 0)
    {
        luigi->work.queue.raised = 0;
        luigi->work.queue.height = 0xA00;
        sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    luigi->work.queue.raised = 1;
    luigi->work.queue.height = 0x700;
    sprite_set_action(mario->child, gWorld->brosFlags.bits.showButtons ? 0 : 2, 0x2093, 0);
    luigi->work.queue.next = gWorld->slots[luigi->work.queue.next]->body.work.queue.next;
    if (luigi->work.queue.next == -1)
    {
        luigi->work.queue.turns--;
        luigi->work.queue.next = mario->work.queue.next;
    }
    mario->target = &gWorld->slots[luigi->work.queue.next]->body;
    copy_pose_offsets(mario->target, mario->child);
    mario->child->sprite->depth = find_lowest_order_pose(mario->child)->depth - 2;
    if (luigi->work.queue.turns > 0)
        return;

    /* out of laps: pick an occupied slot at random (reservoir sampling) */
    obj_free_parts(mario);
    display_flush();
    obj_release(mario->child);
    occupied = 0;
    for (i = 0; i < 6; i++)
    {
        struct Actor *slot = &gWorld->slots[i]->body;
        if (slot->work.queue.next != -2)
        {
            occupied++;
            if (rand_below(occupied, mt19937_next()) == 0)
                mario->target = slot;
        }
    }
    self->state = pair_action_b_follow_a;
}

/* Waits for hero A's current animation to finish, then starts the pair action: hero A's child
 * goes to action 2, hero A takes pose 5, hero B is placed 10 px right of and 6 px above hero A's
 * target, sound 0xA7 plays and hero B starts approaching its partner. */
void pair_action_b_follow_a(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (mario->child != NULL && mario->child->sprite->anim != 2)
            sprite_set_action(mario->child, 2, 0, 0);
        luigi->drawDepth = mario->drawDepth;
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->baseX = luigi->posX = mario->baseX + 0xA00;
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + 0x600;
        play_sound(0xA7, -1);
        self->state = pair_action_approach;
    }
}

/* Hero B walks toward its partner: while it is more than 45 px away, it aims 30 px closer and
 * settles; once close enough it aims at the partner itself and the pair action ends. */
void pair_action_approach(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 stepX;
    s32 stepY;

    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xC, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    /* distances in 1/16 px */
    dx = (target->posX - luigi->posX) / 0x10;
    dy = (target->posY - luigi->posY) / 0x10;
    dist = SQRT(dx * dx + dy * dy);
    if (dist > 0x2D0)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            stepX = DIV(dx * 30, dist);
            stepY = DIV(dy * 30, dist);
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX + stepX,
                          luigi->baseY / 0x100 + luigi->ofsY + stepY, 0, -1);
            {
                u16 height = 0x28;
                luigi->arcHeight = height;
            }
            set_motion_offsets(luigi, 0x600);
        }
    }
    else
    {
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          0, -1);
            {
                u16 height = 0x28;
                luigi->arcHeight = height;
            }
            set_motion_offsets(luigi, 0x600);
        }
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_motion_end_edac;
        return;
    }
    self->state = pair_action_settle;
}

/* One hop of hero B toward its partner: moves it along its jump, switches to the falling pose
   (action 0xB) on the frame it passes the top of the arc (step (ground << 14) / dhStep), and to the
   landing pose (0xA) once it falls below height 0x2600. When it lands it plays sound 0x30 and
   effect 0x2FF9 there, and hands back to pair_action_approach for the next hop. */
void pair_action_settle(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xB, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->sprite->anim == 0xB && luigi->posZ <= 0x25FF && ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xA, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x30, -1);
        effect_spawn_at(0x2FF9, POS_PX(luigi), luigi);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xB, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(self))
            self->state = pair_action_approach;
    }
}

/* Called when hero B's motion ends: re-targets the motion and sprite of both heroes, releases the contact,
 * and sends both heroes back to the finish-rebuild state. */
void hero_b_motion_end_edac(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 linked;
    s32 px;
    s32 py;
    s32 pz;

    step_motion(luigi);
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xB, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->sprite->anim == 0xB && luigi->posZ <= 0x25FF && ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xA, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (!luigi->flags.motion.done)
        return;
    play_sound(0x55, -1);
    obj_release(mario->child);
    luigi->statusArg.bits.value = 0;
    luigi->statusExtra = 0x100;
    linked = resolve_contact_action(luigi, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(1) |
                                        HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (linked == 1)
    {
        obj_slot_update(luigi);
        return;
    }
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        px = target->baseX / 0x100 + target->ofsX;
        py = target->baseY / 0x100 + target->ofsY;
        pz = target->baseZ / 0x100 + target->ofsZ;
        effect_spawn_at(0x6E3, px, py, pz, target);
    }
    play_sound(0x53, -1);
    HERO_RETURN_HOME(luigi, 0x400);
    HERO_RETURN_HOME(mario, 0x400);
}

/* Waits for hero A's sprite to finish. Then plays slot 0xA7, gives A's child action 3, puts hero B 10 px
 * beside and 6 px above hero A (positions are 24.8), and walks it at speed 0x380 to 24 px left of / 12 px
 * below the partner; the next state is hero_b_walk_to_partner_then_pair_af2bc. */
void pair_action_b_follow_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0xA7, -1);
        if (mario->child->sprite->anim != 3)
            sprite_set_action(mario->child, 3, 0, 0);
        luigi->drawDepth = mario->drawDepth;
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 5, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->baseX = luigi->posX = mario->baseX + 0xA00;
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + 0x600;
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 0x18,
                          target->baseY / 0x100 + target->ofsY, target->baseZ / 0x100 + target->ofsZ - 0xC,
                          -1);
            set_motion_start(luigi, 0x380);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_walk_to_partner_then_pair_af2bc;
    }
}

/* Hero B walks toward its partner, then pairs with it: the mirror of hero_a_walk_to_partner_then_pair. Each
 * frame it steps B and draws both heroes; a key press in the window (keys & 2) sets B's timer phase (1 =
 * reached the end, 2 = key pressed). Phase 2 makes B join its partner (a partner-linked flag, a hit and
 * effect 0x2E10) and moves on to hero_b_steps. Once B is grounded it lands its other hit (effect 0x6E3) and
 * moves on to hero_b_set_take_target_state. */
void hero_b_walk_to_partner_then_pair_af2bc(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 fullProgress;
    s32 rate;
    s32 leadStep10;
    s32 leadStep8;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;
    s32 timerMode;
    s32 linkResult;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    end = PATH_END;
    fullProgress = PATH_END;
    step_motion(luigi);
    rate = luigiPart->body.motionStart;
    leadStep10 = end - rate * 10;
    leadStep8 = end - (rate << 3);

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, leadStep10, 40, mario, luigi, target);
        PRESS_WINDOW(luigi, leadStep8, end, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);

    if (timerMode != TIMING_PENDING && step_in_window(luigi, fullProgress, end) && timerMode == TIMING_HIT)
    {
        obj_release(mario->child);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xD, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        target->part->battleFlags.bits.staysUp = 1;
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(3) |
                                   HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            spawnX = target->baseX / 0x100 + target->ofsX;
            spawnY = target->baseY / 0x100 + target->ofsY;
            spawnZ = target->baseZ / 0x100;
            spawnZ += target->ofsZ;
            effect_spawn_at(0x2E10, spawnX, spawnY, spawnZ, target);
        }
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_steps;
        return;
    }

    if (!luigi->flags.motion.done)
        return;
    play_sound(0x63, -1);
    obj_release(mario->child);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 6, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    luigi->statusArg.bits.value = 0;
    luigi->statusExtra = 0x100;
    linkResult = resolve_contact_action(luigi, target, 0, 0,
                                        HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(2) |
                                            HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (linkResult == 1)
    {
        obj_slot_update(luigi);
        return;
    }
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        spawnX = target->baseX / 0x100 + target->ofsX;
        spawnY = target->baseY / 0x100 + target->ofsY;
        spawnZ = target->baseZ / 0x100;
        spawnZ += target->ofsZ;
        effect_spawn_at(0x6E3, spawnX, spawnY, spawnZ, target);
    }
    if (ACTOR_ACTIVE(self))
        self->state = hero_b_set_take_target_state;
}

/* Like pair_action_b_follow_partner, at speed 0x480: once hero A's animation is done, plays sound 0xA7,
 * gives A's child action 3, puts hero B 10 px beside and 6 px above hero A (positions are 24.8), and
 * walks it to 24 px left of / 12 px below the partner; the next state is hero_b_step_threshold_fc4c. */
void hero_b_to_partner_slow(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0xA7, -1);
        if (mario->child->sprite->anim != 3)
            sprite_set_action(mario->child, 3, 0, 0);
        luigi->drawDepth = mario->drawDepth;
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 5, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->baseX = luigi->posX = mario->baseX + (10 << 8);
        luigi->baseY = luigi->posY = mario->baseY;
        luigi->baseZ = luigi->posZ = mario->baseZ + (6 << 8);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 24,
                          target->baseY / 0x100 + target->ofsY, target->baseZ / 0x100 + target->ofsZ - 12,
                          -1);
            set_motion_start(luigi, 0x480);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_threshold_fc4c;
    }
}

/* Hero B steps toward its partner: its progress advances, and inside the window the B key sets the top
   nibble of its timer (a pending command, low 12 bits kept). A pending command of 2 releases its child
   and links it to the partner, with a spark effect when the partner's flags allow it, then hero B moves
   on to hero_b_steps. Once its step flag (0x20) is set, the link is made the same way and hero B goes
   to hero_b_set_take_target_state. */
void hero_b_step_threshold_fc4c(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 stepMid;
    s32 rate;
    s32 leadStep;
    s32 windowLo;
    s32 linkResult;
    s32 spawnX;
    s32 spawnY;
    s32 spawnZ;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    stepEnd = PATH_END;
    stepMid = PATH_END;
    step_motion(luigi);
    rate = luigiPart->body.motionStart;
    leadStep = stepEnd - rate * 10;
    windowLo = stepEnd - (rate << 3);

    if (luigi->progress < stepEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, leadStep, 40, mario, luigi, target);
        PRESS_WINDOW(luigi, windowLo, stepEnd, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepEnd, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);

    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepMid, stepEnd) && timerMode == TIMING_HIT)
    {
        obj_release(mario->child);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xD, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        target->part->battleFlags.bits.staysUp = 1;
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(5) |
                                   HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            spawnX = target->baseX / 0x100 + target->ofsX;
            spawnY = target->baseY / 0x100 + target->ofsY;
            spawnZ = target->baseZ / 0x100;
            spawnZ += target->ofsZ;
            effect_spawn_at(0x2E29, spawnX, spawnY, spawnZ, target);
        }
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_steps;
        return;
    }

    if (!luigi->flags.motion.done)
        return;
    play_sound(0x63, -1);
    obj_release(mario->child);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 6, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    luigi->statusArg.bits.value = 0;
    luigi->statusExtra = 0x100;
    linkResult = resolve_contact_action(luigi, target, 0, 0,
                                        HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(4) |
                                            HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (linkResult == 1)
    {
        obj_slot_update(luigi);
        return;
    }
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        spawnX = target->baseX / 0x100 + target->ofsX;
        spawnY = target->baseY / 0x100 + target->ofsY;
        spawnZ = target->baseZ / 0x100;
        spawnZ += target->ofsZ;
        effect_spawn_at(0x6F7, spawnX, spawnY, spawnZ, target);
    }
    if (ACTOR_ACTIVE(self))
        self->state = hero_b_set_take_target_state;
}

/* Body state: once hero A's sprite animation is done, put both heroes into action 5, set B 0xA to the right
 * of and 6 above A with A's draw order, and send B quickly (speed 0x600) to its partner (0x18 to the left, 12
 * below its offset Z); then go on with hero_b_step_threshold_b05dc. */
void hero_b_to_partner_fast(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0xA7, -1);
        if (mario->child->sprite->anim != 3)
            sprite_set_action(mario->child, 3, 0, 0);
        luigi->drawDepth = mario->drawDepth;
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 5, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        /* positions are 24.8 fixed point */
        luigi->posX = mario->baseX + 0xA00;
        luigi->baseX = luigi->posX;
        luigi->posY = mario->baseY;
        luigi->baseY = luigi->posY;
        luigi->posZ = mario->baseZ + 0x600;
        luigi->baseZ = luigi->posZ;
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 0x18,
                          target->baseY / 0x100 + target->ofsY, target->baseZ / 0x100 + target->ofsZ - 0xC,
                          -1);
            set_motion_start(luigi, 0x600);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_threshold_b05dc;
    }
}

// Hero B's step threshold: B moves on along its step. Near the end (lead8, lead6) it frames the
// pair and shows the cursor tiles, and while B is in the lead6 window pressing A ends the pose
// (action 2) and sets the timer to 0x2000. At the end of the step, or when the pose is finished
// by a button press, the timer goes to 0x1000 and B's action 6 plays. If the timer is 2 after
// that, hero A's next object is released, B's contact is resolved and its effect spawns, and B
// goes on to hero_b_steps. Otherwise the same work runs with the other contact action and goes
// on to hero_b_set_take_target_state.
void hero_b_step_threshold_b05dc(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 lead8;
    s32 lead6;
    s32 link;
    s32 x;
    s32 y;
    s32 z;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    end = PATH_END;
    full = PATH_END;
    step_motion(luigi);
    rate = luigiPart->body.motionStart;
    lead8 = end - (rate << 3);
    lead6 = end - rate * 6;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead8, 40, mario, luigi, target);
        PRESS_WINDOW(luigi, lead6, end, luigi, B_BUTTON, 0x18, 0, 2, 0x2E, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, 0x2E, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end) && tmode == TIMING_HIT)
    {
        obj_release(mario->child);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xD, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        target->part->battleFlags.bits.staysUp = 1;
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(7) |
                                   HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            z = target->baseZ / 0x100;
            z += target->ofsZ;
            effect_spawn_at(0x2E47, x, y, z, target);
        }
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_steps;
        return;
    }

    if (!luigi->flags.motion.done)
        return;
    play_sound(0x63, -1);
    obj_release(mario->child);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 6, 0x2061, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    luigi->statusArg.bits.value = 0;
    luigi->statusExtra = 0x100;
    link = resolve_contact_action(luigi, target, 0, 0,
                                  HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(6) |
                                      HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (link == 1)
    {
        obj_slot_update(luigi);
        return;
    }
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        x = target->baseX / 0x100 + target->ofsX;
        y = target->baseY / 0x100 + target->ofsY;
        z = target->baseZ / 0x100;
        z += target->ofsZ;
        effect_spawn_at(0x70B, x, y, z, target);
    }
    if (ACTOR_ACTIVE(self))
        self->state = hero_b_set_take_target_state;
}
