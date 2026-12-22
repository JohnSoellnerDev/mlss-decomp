/* Sprite effects of the partner jumps and link hits, then the hand-over of the partner to hero
 * B and its end states. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/sprite_fx.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/world_mode.h"
#include "hero/body_steps.h"
#include "hero/body_speed.h"
#include "hero/hero_inline.h"
#include "hero/pair_anim_start.h"
#include "hero/jitter_place.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/*
 * Once hero A's animation has finished: plays sound 0x2B, puts hero B in action 2 (0x2062), and
 * sends hero A on a jump (peak height 0x28, speed 0x399) to 24 px left of its partner's target
 * point, in action 6 (0x2024). Then hands over to hero_a_partner_action_b054.
 */
void hero_a_sprite_place_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    /* sprite flags bit 3: the animation has finished */
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 2, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            u16 peak;

            place_targets(mario, target->baseX / 0x100 + target->ofsX - 0x18,
                          target->baseY / 0x100 + target->ofsY, 0, -1);
            peak = 0x28;
            mario->arcHeight = peak;
            set_motion_offsets(mario, 0x399);
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 6, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_partner_action_b054;
    }
}

static inline void pair_mode_set(u32 bits)
{
    gWorld->mode.bits.pressDone |= bits;
}

static inline u32 pair_mode_other(u32 bits)
{
    return (gWorld->mode.bits.pressOpen & ~bits) != 0;
}

/*
 * Hero A's partner window: each frame it steps hero A, moves hero B onto it, and while the
 * window is open (progress between lead14 and end) waits for a held key (gSys.held bits 1-2)
 * to pick a pose and play the pair frames. The timer's high nibble records the choice; once
 * the window passes, the matching state is set from it (hero_a_place_jump_arc or
 * hero_a_ready_place_mode). When motion is done, hero A's rate is reset and it moves on to
 * hero_a_active_fx_start_step.
 */
void hero_a_partner_action_b054(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 full;
    s32 rate;
    s32 leadFar;
    s32 leadNear;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    full = PATH_END;
    step_motion(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    rate = mario->motionStart;
    leadFar = end - rate * 20;
    leadNear = end - rate * 14;
    end += rate * 8;

    if (mario->progress < end)
        mario->flags.bits.absTarget = 0;

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        if (step_reached(mario, leadFar))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_40(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario, leadNear, end))
        {
            set_body_part(luigi, 2, 0x18, 0, 0);
            if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
                set_body_part(mario, 1, -0x18, 0, 0);
            else if (gWorld->mode.bits.advance == ADVANCE_HINT)
                set_body_part(mario, 0xFF000000, -0x18, 0, 0);

            if (gWorld->mode.bits.advance != ADVANCE_NONE && (gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(7, mario, -0x24, 0);
                obj_free_parts(luigi);
                obj_free_parts(mario);
                pair_mode_set(1);
                if (!pair_mode_other(1))
                {
                    if (gWorld->brosFlags.bits.slowPress)
                        body_speed_100(mario, luigi, target);
                    else
                        body_speed_100(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(mario, TIMING_OTHER_BUTTON);
            }
            else if ((gSys.keys[1].pressed & 2) != 0)
            {
                body_set_pose(1, luigi, 0x2E, -8);
                obj_free_parts(luigi);
                obj_free_parts(mario);
                pair_mode_set(2);
                if (!pair_mode_other(2))
                {
                    if (gWorld->brosFlags.bits.slowPress)
                        body_speed_100(mario, luigi, target);
                    else
                        body_speed_100(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(mario, TIMING_HIT);
            }
        }

        if (TIMING_RESULT(mario) == TIMING_PENDING)
        {
            if (step_reached(mario, end))
            {
                pair_mode_set(2);
                SET_TIMING_RESULT(mario, TIMING_MISSED);
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_100(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                display_flush();
                obj_free_parts(luigi);
                obj_free_parts(mario);
            }
            else if (mario->progress <= end && (gSys.keys[1].pressed & 3) != 0)
            {
                pair_mode_set(2);
                if (!pair_mode_other(2))
                {
                    SET_TIMING_RESULT(mario, TIMING_MISSED);
                    obj_free_parts(mario);
                    if (gWorld->brosFlags.bits.slowPress)
                        body_speed_100(mario, luigi, target);
                    else
                        body_speed_100(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                    body_set_pose(6, luigi, 0x2E, -8);
                }
            }
        }
    }
    tmode = TIMING_RESULT(mario);

    if (tmode != TIMING_PENDING && step_in_window(mario, full, end))
    {
        if (tmode == TIMING_HIT)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, hero_a_place_jump_arc);
            return;
        }
        if (tmode == TIMING_OTHER_BUTTON)
        {
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            enter_state(self, hero_a_ready_place_mode);
            return;
        }
    }

    if (step_reached(mario, PATH_END) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 0xB, 0x2033, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7C, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 0, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xA, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY, 0x10,
                      -1);
        set_motion_start(mario, 0x100);
    }
    mario->motionStart = DIV(PATH_END, 4);
    self->state = hero_a_active_fx_start_step;
}

/* Moves hero A on; once its motion is done: sound 0xAF, hero A plays action 7 and hero B action 0xB
   (both one-shot), effect 0x6E3 at hero B (0x1C px ahead, 0x18 up), and hero A starts a 5-frame step
   before the pair goes on to sprite_fx_hero_a_active_link_partner. */
void hero_a_active_fx_start_step(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xB, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0x6E3, luigi->posX / 0x100 + 0x1C, luigi->posY / 0x100, luigi->posZ / 0x100 + 0x18,
                        luigi);
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 5);
        }
        self->state = sprite_fx_hero_a_active_link_partner;
    }
}

/* Advances hero A's progress towards the partner. Once it's done: plays sound 0x7D, resets A's scale,
   resolves A's contact with the partner and counts it, spawns effect 0x2FE6 at the partner (0x14 to
   its left, height 16) if its data has hp > 0 or staysUp, and goes on to
   hero_a_sprite_place_pose5. */
void sprite_fx_hero_a_active_link_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    struct ActorPart *partnerData;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x7D, -1);
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_AS_HAMMER |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        partnerData = target->part;
        if (partnerData->hp > 0 || partnerData->battleFlags.bits.staysUp)
        {
            s32 fxX = target->baseX / 0x100 + target->ofsX - 0x14;
            s32 fxY = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x2FE6, fxX, fxY, 0x10, target);
        }
        self->state = hero_a_sprite_place_pose5;
    }
}

/* Once hero A's animation has finished, sends it on a jump (speed 0x500) to 32 px left of its own
   target point, landing 4 above it, plays action 5 one-shot (image SPRITE_MARIO, or SPRITE_LUIGI when its data
   has a pose index) and goes on to hero_pair_a_active_place_finish. */
void hero_a_sprite_place_pose5(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, mario->baseX / 0x100 + mario->ofsX - 0x20,
                          mario->baseY / 0x100 + mario->ofsY, 0, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 4;
            set_motion_offsets(mario, 0x500);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_JUMP);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_a_active_place_finish;
    }
}

/* Steps hero A's motion; once it has finished, hands hero B to hero_b_anim_c_then_clear, then sends
   hero A back to its home spot, gives it its idle pose facing along its span, and hands it to
   enter_finish_rebuild. */
void hero_pair_a_active_place_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
            luigi->state = hero_b_anim_c_then_clear;
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
    }
}

/* Once hero B's animation has finished: plays sound 0x2B, gives B action 5 (its pose variant)
   facing mirrored, sends it to 24 px left of its target, 32 px up, and moves on to
   hero_b_active_place_finish. */
void hero_b_sprite_place_mirror(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->sprite->oam.bits.flipX = 1;
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 0x18,
                          luigi->baseY / 0x100 + luigi->ofsY, 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x20;
            set_motion_offsets(luigi, 0x600);
        }
        self->state = hero_b_active_place_finish;
    }
}

/* Steps hero B's motion; once it has finished, sends hero B back to its home spot, gives it its idle
   pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_b_active_place_finish(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        HERO_REST_AND_END(luigi);
    }
}

/* Starts hero A's jump onto the partner body: resets hero B's effect animation, plays sound 0x62,
 * sets A's jump pose (action 9, image 0x2033), aims A at its own x/y on top of the partner (its top
 * height + 6), with a peak of top + 0x900 / (top^2 / 64 + 0x30), and moves on to
 * hero_a_jump_step_bc114. */
void hero_a_place_jump_arc(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 top;
    s32 divisor;
    s32 (*div)(s32, s32);

    if (ACTOR_ACTIVE(luigi))
        luigi->state = hero_b_fx_anim_reset;
    play_sound(0x62, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 9, 0x2033, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, mario->baseX / 0x100, mario->baseY / 0x100,
                      target->baseZ / 0x100 + target->ofsZ + 6, -1);
        /* the target's top: its own z offset if it is its data's main self, else its frame's */
        if (target == &target->part->body)
        {
            top = target->ofsZ;
        }
        else
        {
            find_frame_entry(target, 0);
            top = target->boxMaxZ;
        }
        top += target->baseZ / 0x100;
        div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        divisor = (top * top) / 0x40 + 0x30;
        top += div(0x900, divisor);
        mario->arcHeight = top;
        set_motion_offsets(mario, 0x300);
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_jump_step_bc114;
}

/* World.layerFlags: slow everything down while a timed press is due. */
#define WORLD_SLOW_TIMING 8

/* body_speed_50 or body_speed_100, by the world's slow-timing flag. */
static inline void frames_by_speed(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    if ((gWorld->brosFlags.byte & WORLD_SLOW_TIMING) != 0)
        body_speed_50(a, b, partner);
    else
        body_speed_100(a, b, partner);
}

void hero_a_jump_step_bc114(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 promptStart;
    s32 windowStart;
    s32 hitFrom;
    u16 windowEnd;
    u16 landing;
    s16 rate;
    s32 result;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    promptStart = PATH_END;
    windowStart = PATH_END;
    step_motion(mario);
    rate = mario->motionStart;
    promptStart -= rate * 18;
    windowStart += rate * -12;
    hitFrom = windowStart;
    windowEnd = PATH_END;
    landing = PATH_END;
    if (mario->progress < windowEnd)
    {
        mario->flags.bits.absTarget = 0;
    }
    if ((TIMING_RESULT(mario) & 0xF) == TIMING_PENDING)
    {
        if (step_reached(mario, promptStart))
        {
            frames_by_speed(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }
        if (step_in_window(mario, windowStart, windowEnd))
        {
            set_body_part(mario, 1, 0x18, 4, 1);
            if ((gSys.keys[1].pressed & A_BUTTON) != 0)
            {
                body_set_pose(2, mario, -8, -0x24);
                SET_TIMING_RESULT(mario, TIMING_HIT);
            }
        }
        if ((TIMING_RESULT(mario) & 0xF) == TIMING_PENDING)
        {
            if (step_reached(mario, landing))
            {
                press_mark_a_done();
                SET_TIMING_RESULT(mario, TIMING_MISSED);
                if (gWorld->brosFlags.bits.slowPress)
                {
                    body_speed_100(mario, luigi, target);
                }
                else
                {
                    body_speed_100(mario, luigi, target);
                }
                display_flush();
                obj_free_parts(mario);
            }
            else if (mario->progress <= landing)
            {
                if ((gSys.keys[1].pressed & A_BUTTON) != 0 ||
                    (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                {
                    press_mark_a_done();
                    if ((gWorld->mode.bits.pressOpen & (~1)) == 0)
                    {
                        SET_TIMING_RESULT(mario, TIMING_MISSED);
                        if (gWorld->brosFlags.bits.slowPress)
                        {
                            body_speed_100(mario, luigi, target);
                        }
                        else
                        {
                            body_speed_100(mario, luigi, target);
                        }
                        display_flush();
                        obj_free_parts(mario);
                        body_set_pose(6, mario, -8, -0x24);
                    }
                }
            }
        }
    }
    result = TIMING_RESULT(mario) & 0xF;
    if (((result != TIMING_PENDING) && step_in_window(mario, hitFrom, landing)) && (result == TIMING_HIT))
    {
        if (ACTOR_ACTIVE(mario))
        {
            mario->state = hero_a_link_partner_anim;
        }
        return;
    }

    if (step_reached(mario, promptStart) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 10, 0x2033, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (!mario->flags.motion.done)
    {
        return;
    }
    play_sound(0x65, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 3, 0x2033, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, (mario->baseX / 0x100) + mario->ofsX, (mario->baseY / 0x100) + mario->ofsY, 0,
                      -1);
        set_motion_speed_aux(mario, 0, 0x66);
    }
    self->state = hero_a_z_cross_link_fx;
}

/* sprite_set_action ids for a hero standing still, without and with a pose. */

/* Hero A drops onto its target (body->partner). The frame its height crosses 4 pixels below the
   target's top, the attack hits (resolve_contact_action) and a target that survives gets effect
   0x6E3. When the drop ends: sound 0x2E, landing dust (effect 0x1E), action 0x2033, then
   hero_a_wait_visible_anim_33. */
void hero_a_z_cross_link_fx(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *target = self->target;
    s32 hitZ;
    s32 x;
    s32 y;

    step_motion_scaled(mario);
    hitZ = target->baseZ + (target->ofsZ << 8) - 0x400;
    if ((mario->posZ - hitZ) * (mario->baseZ - hitZ) < 0)
    {
        marioPart->body.statusArg.bits.value = 0;
        marioPart->body.statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_AS_HAMMER |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6E3, x, y, 0x14, target);
        }
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, mario->posX / 0x100, mario->posY / 0x100 + 2, mario->posZ / 0x100, mario);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 5, 0x2033, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_wait_visible_anim_33;
    }
}

// Once hero A's sprite has flag 8 set, both heroes (B first, each only in body mode 2 or 4) are
// put at their data's target (8.8 fixed point), start moving at speed 0x400, take the standing
// action (SPRITE_MARIO_REST unposed, SPRITE_LUIGI_REST posed) facing along their span, and hand over to
// finish_rebuild_checked.
void hero_pair_place_finish_a_sprite(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (mario->sprite->flags.bits.animDone)
    {
        // Hero B: place at the target and start moving.
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        // Standing action, mirrored when span.a >= span.b.
        HERO_REST_AND_END(luigi);

        // Hero A: the same.
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Hero B's part of hero A's jump onto the partner (set by hero_a_place_jump_arc): sound 0x62, effect 0x5DF at
 * hero B, and an active hero B plays action 3 (images 0x2062) in sprite mode 1. Clears its
 * drawGroup/drawDepth, then waits in hero_b_active_place_action. */
void hero_b_fx_anim_reset(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x62, -1);
    effect_spawn_at(0x5DF, POS_PX(luigi), luigi);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 3, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    self->state = hero_b_active_place_action;
}

/* Once hero B's animation has finished: sound 0x53, and an active hero B hops (arc 0x18 high, speed
   0x400) back to 0x20 pixels left of its own target plus its offsets, then plays action 5 and goes
   on with hero_b_fx_and_end. */
void hero_b_active_place_action(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    s32 x;
    u16 arcHeight;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            // Own target, 8.8 fixed point rounded toward 0.
            x = luigi->baseX / 0x100 + luigiPart->body.ofsX - 0x20;
            place_targets(luigi, x, luigi->baseY / 0x100 + luigiPart->body.ofsY, 0, -1);
            arcHeight = 0x18;
            luigiPart->body.arcHeight = arcHeight;
            set_motion_offsets(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->state = hero_b_fx_and_end;
            start_action_5(luigi);
        }
    }
}

/* Sets the top bits of the world's mode byte, then, if hero A is active on the field, places hero A's body at its
   target (rounded from 8.8 to whole pixels, plus its offsets), sets its height to 0x18 and its motion offsets to 0x300.
   Afterwards the body waits in hero_pair_b_follow_partner. */
void hero_a_ready_place_mode(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    s32 x;
    u16 height;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    if (ACTOR_ACTIVE(&marioPart->body))
    {
        x = mario->baseX / 0x100 + mario->ofsX;
        place_targets(mario, x, mario->baseY / 0x100 + mario->ofsY, 0x17, -1);
        height = 0x18;
        marioPart->body.arcHeight = height;
        set_motion_offsets(mario, 0x300);
    }
    self->state = hero_pair_b_follow_partner;
}

/* Moves hero A on to its jump target. Once it gets there: hero A loops action 1 of sprite 0x2024,
   hero B (if active) runs to 0x18 px right of the target (body->partner) at speed 0x166, hero B's
   timer loses its top 4 bits, and hero_b_step_window_bcd28 takes over. */
void hero_pair_b_follow_partner(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 x;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 1, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            /* 8.8 fixed point to pixels, rounding towards zero */
            x = target->baseX / 0x100 + target->ofsX + 0x18;
            place_targets(luigi, x, target->baseY / 0x100 + target->ofsY, 0, -1);
            set_motion_start(luigi, 0x166);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_window_bcd28;
    }
}

/* Hero B step window: the window is set by the hero's rate (the lead-in, the start and
   the end); the A key or B key inside it sets the pose and the timer, a reached step
   ends it, and a timer mode above 1 hands over to the partner link. Otherwise both
   heroes get their next animation and the rate for the next state. */
void hero_b_step_window_bcd28(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 rate;
    s32 leadFar;
    s32 leadNear;
    s32 stepFull;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    step_motion(luigi);
    rate = luigi->motionStart;
    leadFar = stepEnd - rate * 30;
    stepFull = leadNear = stepEnd - (((((rate << 1) + rate) << 2) + rate) << 1);
    stepEnd -= rate * 14;

    if (luigi->progress < stepEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        if (step_reached(luigi, leadFar))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_25(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(luigi, leadNear, stepEnd))
        {
            set_body_part(luigi, 2, 0x18, 0, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                obj_free_parts(luigi);
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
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
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                }
            }
        }
    }
    /* a timer mode above 1 inside the window links to the target */
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepFull, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_b_link_partner_fx_rate);
        return;
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x38, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xD, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        luigi->drawGroup = 0;
        luigi->drawDepth = 0;
        if (ACTOR_ACTIVE(luigi))
            luigi->state = hero_b_wait_visible_anim_e;
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 9, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 5);
        }
        self->state = hero_a_link_partner_fx;
    }
}

/* Hero A moves on (state_stack_advance_progress) until its motion is done; then the hit lands on its
   target (body->partner): sound 0x7E, attack 0x0403238A resolved and counted, and a target that
   survives gets effect 0 at its position. Next state: hero_a_sprite_place_pose6. */
void hero_a_link_partner_fx(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *target;
    s32 x;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    target = self->target;
    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x7E, -1);
        marioPart->body.statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_AS_HAMMER |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            // Target position, 8.8 fixed point rounded toward 0.
            x = target->baseX / 0x100 + target->ofsX;
            effect_spawn_at(0, x, target->baseY / 0x100 + target->ofsY, 0, target);
        }
        self->state = hero_a_sprite_place_pose6;
    }
}

/* Once hero A's animation has finished: an active hero A hops (arc 2 above its target, speed 0x300)
   back to 0x20 pixels left of its own target plus its offsets, playing action 6 of its pose
   (SPRITE_MARIO, or SPRITE_LUIGI when it has a pose index). Then hero_a_slot_pose_anim lands it. */
void hero_a_sprite_place_pose6(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    s32 x;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    if (mario->sprite->flags.bits.animDone) /* animation done */
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            // Own target, 8.8 fixed point rounded toward 0.
            x = mario->baseX / 0x100 + marioPart->body.ofsX - 0x20;
            place_targets(mario, x, mario->baseY / 0x100 + marioPart->body.ofsY, 0, -1);
            marioPart->body.arcHeight = mario->baseZ / 0x100 + 2;
            set_motion_offsets(mario, 0x300);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_FALL);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_slot_pose_anim;
    }
}

/*
 * Hero A's pose animation step. Once the body reaches its motion target, it sets slot 0x2E. If the
 * body is on the field, it starts the sprite's action 8 (the posed image when the data has a pose
 * index) and sets the sprite to mode 1. Then the body moves on to hero_a_place_pose_finish.
 */
void hero_a_slot_pose_anim(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_SET_ACTION(mario, HERO_LAND);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_place_pose_finish;
    }
}

/*
 * Follows hero_a_slot_pose_anim: once hero A's animation has finished, an active hero A walks back
 * to its data's home spot (8.8 fixed point, speed 0x400), stands (posed when it has a pose) facing
 * along its span, and is handed to enter_finish_rebuild.
 */
void hero_a_place_pose_finish(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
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
    }
}

/*
 * Waits for hero B's animation to finish. Then an active hero B is sent off to the right of
 * the focus object (0x110 pixels past its last X, at its own Y offset), stands (posed when it
 * has a pose) facing along its span, and the owner moves on to hero_b_step_place_pose_finish.
 */
void hero_b_place_last_pose(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    s32 offsetY;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            offsetY = luigi->baseY / 0x100;
            place_targets(luigi, obj_last_x(focus_obj()) + 0x110, obj_last_y(focus_obj()) + offsetY, 0, -1);
            set_motion_start(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_REST(luigi);
            luigi->sprite->oam.bits.flipX = PATH_GOES_LEFT(luigi);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_step_place_pose_finish;
    }
}

/*
 * Follows hero_b_place_last_pose: steps hero B's motion off to the right. Once it arrives, hero B
 * jumps 0x130 pixels back to the left and, while active on the field, walks back to its data's
 * home spot (speed 0x400), stands (posed when it has a pose) facing along its span, and is handed
 * to enter_finish_rebuild.
 */
void hero_b_step_place_pose_finish(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    step_motion(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        luigi->posX -= 0x13000;
        luigi->baseX = luigi->posX;
        if (ACTOR_ACTIVE(&luigiPart->body))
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

/* Hero A's first hit on its target (owner->partner): the target can't be defeated by it (battleFlags
   bit 1), the attack 0x0403248A is resolved and counted, and a surviving target gets effect 0x733.
   Then the A-press count (dash.presses) and its deadline (dash.until) are reset, an active hero A plays action
   0x2033, and the next state is hero_a_place_at_partner_rate. */
void hero_a_link_partner_anim(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *target;
    s32 x;
    s32 y;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    target = self->target;
    target->part->battleFlags.bits.staysUp = 1;
    marioPart->body.statusArg.bits.value = 0;
    mario->statusExtra = 0x100;
    resolve_contact_action(mario, target, 0, 0,
                           HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_HAMMER |
                               HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
    mario->count++;
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        x = target->baseX / 0x100 + target->ofsX;
        y = target->baseY / 0x100 + target->ofsY;
        effect_spawn_at(0x733, x, y, 0x10, target);
    }
    mario->work.dash.until = mario->progress + 0x28000;
    mario->work.dash.presses = 0;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 1, 0x2033, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }
    set_body_part(mario, 1, 0x18, 4, 0);
    self->state = hero_a_place_at_partner_rate;
}

/* State: if hero A is on the field, starts its move (speed 0x400) to its own target x/y at the partner's
 * height; restarts its progress at a rate of 0x4000 / 50 a frame with the done flag clear, sets its body
 * part, and continues in hero_a_press_link_080bdbb0. */
void hero_a_place_at_partner_rate(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *target;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    target = self->target;
    if (ACTOR_ACTIVE(&marioPart->body))
    {
        place_targets(mario, mario->baseX / 0x100, mario->baseY / 0x100, target->baseZ / 0x100, -1);
        set_motion_start(mario, 0x400);
    }
    if (ACTOR_ACTIVE(mario))
    {
        START_PATH(mario, 50);
    }
    set_body_part(mario, 1, 0x18, 4, 0);
    self->state = hero_a_press_link_080bdbb0;
}

/* Hero A counts its own presses; enough of them (or a long enough press) link it to the partner
   and drop it into the finish state. Once the link is active, both heroes are placed back at
   their targets, or hero A gets a target beside its own and moves on to the pose animation. */
void hero_a_press_link_080bdbb0(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(mario);
    set_body_part(mario, 1, 0x18, 4, 0);
    if (gSys.keys[1].pressed & 1)
        mario->work.dash.presses++;
    if ((mario->motionSpeed == 0x100 && mario->work.dash.presses > 0) || mario->work.dash.presses > 2)
    {
        body_set_pose(2, mario, -8, -0x24);
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, target, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_HAMMER |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 x;
            s32 y;
            x = target->baseX / 0x100 + target->ofsX;
            y = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x733, x, y, 0x10, target);
        }
        mario->work.dash.until = mario->progress + 0x28000;
        mario->work.dash.presses = 0;
    }
    if (mario->work.dash.until < mario->progress)
        mario->flags.bits.absTarget = 1;
    if (!mario->flags.motion.done)
        return;

    play_sound(0x88, -1);
    body_speed_reset(mario, luigi, target);
    display_flush();
    obj_free_parts(mario);
    target->part->battleFlags.bits.staysUp = 0;
    if (target->part->hp == 0)
        obj_stop(target);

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

    if (mario->posZ == 0)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
    else
    {
        if (ACTOR_ACTIVE(mario))
        {
            s32 x;
            s32 y;
            x = mario->baseX / 0x100 + mario->ofsX;
            y = mario->baseY / 0x100 + mario->ofsY;
            place_targets(mario, x, y, 0, -1);
            set_motion_speed_aux(mario, 0, 0x66);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_FALL);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_active_slot_pose_anim;
    }
}

static inline void *world_tracked_obj(void)
{
    return gWorld->battleMap;
}

/* Plays hero A's pose animation step; once its progress is done it clears slot 0x2E's value and, for the two
 * pose modes (mode & 6 == 2 or 4), starts the pose action on its sprite (the pose index -1 picks the plain
 * action 0x2000), marks the sprite, and moves the body on to hero_a_place_pose_finish_2. */
void hero_a_active_slot_pose_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion_scaled(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_LAND);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_place_pose_finish_2;
    }
}

/* State: once hero A's animation ends, sends A back to its home spot (speed 0x400), gives it its
   idle pose (art SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose) mirrored unless span.a < span.b, and
   hands it to enter_finish_rebuild. */
void hero_a_place_pose_finish_2(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            // Home position, 8.8 fixed point rounded toward 0.
            HERO_WALK_HOME(mario, 0x400);
        }
        HERO_REST_AND_END(mario);
    }
}

/*
 * Hero B links up with the partner: the partner can't be defeated by the hit (staysUp)
 * and is marked linked, and a partner already on the ground (targetZ 0) moves on to
 * hero_a_join_partner_next. Hero B gets effect 0x5DF at its position and, while active, plays
 * action 0x2062 and starts an 8-frame motion. The next state is hero_b_follow_partner_offset.
 */
void hero_b_link_partner_fx_rate(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->part->battleFlags.bits.staysUp = 1;
    target->work.partner.joined = 1;
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
        target->state = hero_a_join_partner_next;
    effect_spawn_at(0x5DF, POS_PX(luigi), luigi);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 4, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    if (ACTOR_ACTIVE(luigi))
    {
        /* progress runs from 0 to 0x4000 in 8 frames */
        START_PATH(luigi, 8);
    }
    self->state = hero_b_follow_partner_offset;
}

/* Advances hero B's motion progress. While the partner is linked, it moves on to hero_a_join_partner_next (if
 * active) once hero B's z offset scaled by the progress (ofsZ * progress / 0x4000) passes the partner's
 * height. When the motion is done, hero B (if active) heads for the partner's position plus the partner's
 * offset and plays action 5, and the step continues with hero_b_ratio_release_a. */
void hero_b_follow_partner_offset(struct Actor *self)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(luigi);
    if (target->work.partner.joined != 0 &&
        (target->baseZ << 6) < luigiPart->body.ofsZ * luigiPart->body.progress && ACTOR_ACTIVE(target))
        target->state = hero_a_join_partner_next;
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          0, -1);
            luigi->arcHeight = 0x20;
            set_motion_offsets(luigi, 0x600);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_ratio_release_a;
    }
}

/* Each frame: steps hero B, and when its progress reaches the release point (wideHi << 14 / wideLo), drops
 * the partner link and sets B's release pose. Once B is grounded, it returns A to its idle action and hands
 * this body over to hero_a_timer_step_080be698. */
void hero_b_ratio_release_a(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;
    u32 wideLo;
    u32 wideHi;
    u32 *partnerLink;
    s32 reached;
    s32 releaseStep;
    s32 progress;

    step_motion(luigi);
    wideLo = luigiPart->body.dhStep;
    wideHi = luigiPart->body.ground;
    releaseStep = DIV(wideHi << 14, wideLo);
    if (luigiPart->body.timer > releaseStep)
    {
        reached = FALSE;
    }
    else
    {
        progress = luigiPart->body.progress;
        reached = TRUE;
        if (progress < releaseStep)
            reached = FALSE;
    }
    partnerLink = &target->work.partner.joined;
    if (reached != FALSE)
    {
        if (*partnerLink != 0)
        {
            *partnerLink = 0;
            body_set_pose(6, luigi, 0x2E, 8);
            target->part->battleFlags.bits.staysUp = 0;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_FALL);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    if (*partnerLink != 0 && target->baseZ < (luigi->posZ + luigi->ofsZ) && ACTOR_ACTIVE(target))
        target->state = hero_a_join_partner_next;
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, -1, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 1, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0xA);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_timer_step_080be698;
    }
}

/* Per frame while hero A is in its timed phase (entered from hero_b_ratio_release_a): steps A's progress,
 * redraws both heroes until A reaches the end point (0x4000), and watches the player's keys and the world
 * mode. The top 4 bits of body_a->timer hold the phase: 1 = reached the end, 2 = a key was pressed; a phase
 * above 1 hands over to hero_a_effect_link_rate_next. When A is grounded, it hands the body on to
 * hero_a_place_offset_speed. */
void hero_a_timer_step_080be698(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 start;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    start = 0;
    state_stack_advance_progress(mario);

    if (mario->progress < end)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        if (step_reached(mario, start))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_25(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario, start, end))
        {
            set_body_part(mario, 1, -0x18, 0, 0);
            if ((gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(1, mario, -0x2A, 0x10);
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
            else if (mario->progress <= end)
            {
                if (gSys.keys[1].pressed & 1 || (gSys.keys[1].pressed & 3) != 0)
                {
                    press_mark_a_done();
                    if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                    {
                        SET_TIMING_RESULT(mario, TIMING_MISSED);
                        body_speed_reset(mario, luigi, target);
                        display_flush();
                        obj_free_parts(mario);
                        body_set_pose(6, mario, -0x2A, 0x10);
                    }
                }
            }
        }
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, start, end) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_effect_link_rate_next);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    if (ACTOR_ACTIVE(luigi))
        luigi->state = hero_b_start_anim_f;
    self = mario;
    if (ACTOR_ACTIVE(self))
    {
        sprite_set_action(self, 9, 0x2024, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_place_offset_speed;
}

/* State: once hero A's animation ends, sends A (while on the field) from where it stands to its
   point plus its own offset (ofsX, ofsY) at height 0, starting at speed 0 with acceleration 0x66,
   plays action 6 (art SPRITE_MARIO, or SPRITE_LUIGI when it has a pose) and goes on to
   hero_a_active_slot_pose_anim_2. */
void hero_a_place_offset_speed(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, mario->baseX / 0x100 + marioPart->body.ofsX,
                          mario->baseY / 0x100 + marioPart->body.ofsY, 0, -1);
            set_motion_speed_aux(mario, 0, 0x66);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_FALL);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_active_slot_pose_anim_2;
    }
}

/* Hero A's pose animation step: once Hero A's motion finishes, clears slot 0x2E, sets its sprite action (pose
 * 8, with a different arg when the data has no pose index), marks the sprite's mode bits when the mode is 2
 * or 4, and advances to the pose-finish state. */
void hero_a_active_slot_pose_anim_2(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion_scaled(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_LAND);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_place_pose_finish_3;
    }
}

/*
 * Pair-move state after hero_a_active_slot_pose_anim_2 (same as hero_a_place_pose_finish_2):
 * once hero A's animation has finished and while it is on the field, it heads back to its
 * record's target (24.8 fixed point, rounded toward zero to whole units) at speed 0x400, takes
 * action 0 (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces along its span and ends the move
 * through enter_finish_rebuild.
 */
void hero_a_place_pose_finish_3(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Hero A takes the joined object as its partner: unless the object's slot forbids it, play
 * the join effects, find the object's main part if it has several, link it to the joined body,
 * send it back to its home position and continue with step_end_and_partner_next. */
void hero_a_join_partner_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *owner;
    struct ActorPart *part;
    void (*next)(struct Actor *);

    if (self->part->template->reaction.byte & REACTION_AVOIDS_HAMMER)
    {
        next = NULL;
    }
    else
    {
        body_set_pose(2, luigi, 0x2E, 8);
        owner = self;
        play_sound(0x114, -1);

        self->part->battleFlags.bits.bit3 = 1;
        mario->statusArg.bits.value = 0;
        mario->statusExtra = 0x100;
        resolve_contact_action(mario, self, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_PIERCES |
                                   HIT_POPUP_ON_GROUND);
        mario->count++;
        if (self->part->hp > 0 || self->part->battleFlags.bits.staysUp)
        {
            s32 fx = self->baseX / 0x100 + self->ofsX;
            s32 fy = self->baseY / 0x100 + self->ofsY;
            effect_spawn_at(0x2E93, fx, fy, 0x16, self);
        }
        self->work.partner.joined = 0;
        if (self->part->link != NULL)
        {
            /* a multi-part object: data->first starts its list of parts */
            self->state = NULL;
            part = self->part;
            while (!part->template->status.bits.mainPart)
            {
                part = part->link;
            }
            self = &part->body;
            self->motionSpeed = owner->motionSpeed;
        }
        self->target = owner;
        if (ACTOR_ACTIVE(self))
        {
            place_targets(self, HOME_PX(self->part), -1);
            self->arcHeight = self->part->homeZ / 0x100 + 0x60;
            set_motion_offsets(self, 0x600);
        }
        next = step_end_and_partner_next;
    }
    self->state = next;
}

/* Once hero B's sprite animation has finished, shifts hero B 0x20 pixels along x, then (if active) sends it
 * toward the tracked object's last position (x + 0x110, y + its own target y), plays the standing pose
 * (action 0) facing along its span and continues with hero_b_step_place_pose_finish. */
void hero_b_shift_place_pose_next(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 targetY;
    s32 x;
    s32 y;

    if (luigi->sprite->flags.bits.animDone)
    {
        luigi->baseX += 0x20 << 8;
        luigi->posX = luigi->baseX;
        if (ACTOR_ACTIVE(luigi))
        {
            targetY = luigi->baseY / 0x100;
            x = obj_last_x(world_tracked_obj()) + 0x110;
            y = obj_last_y(world_tracked_obj()) + targetY;
            place_targets(luigi, x, y, 0, -1);
            set_motion_start(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_REST_POSE(luigi);
        }
        if (ACTOR_ACTIVE(luigi))
            luigi->state = hero_b_step_place_pose_finish;
    }
}

/* Hero A links up with the partner: the partner is marked linked, effect 0x2FE6 appears beside hero A
 * (x + 0x1C, z + 0x10) and, while active, hero A plays action 2 (art 0x2025) and starts a 5-frame
 * motion. The next state is hero_a_height_decay_next, which lowers hero A to the ground. */
void hero_a_effect_link_rate_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    self->target->work.partner.joined = 1;
    effect_spawn_at(0x2FE6, mario->posX / 0x100 + 0x1C, mario->posY / 0x100, mario->posZ / 0x100 + 0x10,
                    mario);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 2, 0x2025, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario))
    {
        /* progress runs from 0 to 0x4000 in 5 frames */
        START_PATH(mario, 5);
    }
    self->state = hero_a_height_decay_next;
}

/* Lowers hero A to the ground over its progress run (set up by hero_a_effect_link_rate_next): each
 * frame its height is scaled by the share of the run still left, so it falls in a straight line
 * and lands when the run ends. Then sound 0x7D plays, hero B (while active) plays action 1
 * (art 0x2062), and the next state is hero_a_random_jitter_rate_next. */
void hero_a_height_decay_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 remain;
    s32 newZ;

    state_stack_advance_progress(mario);
    /* progress still to go to 0x4000; last frame there was `rate` more */
    remain = 0x4000 - mario->progress;
    if (remain >= 0 && mario->posZ != 0)
    {
        newZ = DIV(mario->posZ * remain, remain + mario->motionStart);
    }
    else
    {
        newZ = 0;
    }
    mario->posZ = newZ;
    /* flags bit 5: the progress run has finished */
    if (mario->flags.motion.done)
    {
        play_sound(0x7D, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 1, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_random_jitter_rate_next;
    }
}

extern s8 gTimerX[][2];
extern s8 gTimerRange[];

void hero_a_random_jitter_rate_next(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    s16 frame;
    s32 jitterX;
    s32 jitterY;

    if (mario->sprite->flags.bits.animDone)
    {
        frame = TIMING_COUNT(&marioPart->body);
        if ((u16)frame <= 3)
        {
            marioPart->body.dy = gTimerX[frame][0];
            marioPart->body.dh = gTimerX[TIMING_COUNT(&marioPart->body)][1];
        }
        else
        {
            s8 *box = gTimerRange;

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
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = mario->dy != 0 ? DIV(PATH_END, mario->dy) : 0x4000;
            mario->progress = 0;
            mario->flags.bits.absTarget = 0;
        }
        self->state = hero_wait_then_hand_over;
    }
}

/* Hero B's wait step. Pressing A or B while it's active hands over to hero A. Once B's partner is idle and
 * high enough, hero A's timer is cleared and B moves on to hero_a_step_wait_f5c8. */
void hero_wait_then_hand_over(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    if ((gSys.keys[1].pressed & 3) != 0 && ACTOR_ACTIVE(self))
        self->state = hero_a_hand_over;
    if (target->state != NULL)
    {
        if (target->baseZ < target->posZ)
            return;
        if (mario->dh < (target->posZ / 0x100))
            return;
    }
    SET_TIMING_RESULT(mario, TIMING_PENDING);
    self->state = hero_a_step_wait_f5c8;
}

/* Hero A waits at its step: it plays the wait frames, takes the link/hand-over keys, and once the timer's
 * mode says so it switches the body to link_partner_and_hero_b or hero_a_hand_over. */
void hero_a_step_wait_f5c8(struct Actor *self)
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
    state_stack_advance_progress(mario);

    if (mario->progress < stepEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        if (step_reached(mario, stepStart))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_25(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(mario, stepStart, stepEnd))
        {
            set_body_part(luigi, 2, 0x18, 0, 0);
            if ((gSys.keys[1].pressed & 2) != 0)
            {
                obj_free_parts(luigi);
                press_mark_b_done();
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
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
                if ((gWorld->mode.bits.pressOpen & ~2) == 0)
                {
                    SET_TIMING_RESULT(mario, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                }
            }
        }
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, link_partner_and_hero_b);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    if (ACTOR_ACTIVE(mario))
    {
        START_PATH(mario, 1);
    }
    self->state = hero_a_hand_over;
}

extern const s8 gHandOverJitterStart[][2]; /* x, y jitter for the first frames */
extern s8 gHandOverDriftRange[];
extern const u8 gHandOverLimitTable[];

/* Once hero A's progress is done, the partner link is released (sound 0x30) and the hand-over
   starts: hero A takes its pose, rises to height 8 at its target (hovering 0x18) over 15 frames, and
   hero B walks under it over 12 frames. Then hero_b_after_hand_over takes over. */
void hero_a_hand_over(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    state_stack_advance_progress(mario);
    if (mario->flags.motion.done)
    {
        target->work.partner.joined = 0;
        play_sound(0x30, -1);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_JUMP);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario))
        {
            u16 hoverHeight;
            place_targets(mario, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY, 8,
                          -1);
            hoverHeight = 0x18;
            mario->arcHeight = hoverHeight;
            set_motion_offsets(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0xF);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY, 0,
                          -1);
            set_motion_start(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 0xC);
        }
        self->state = hero_b_after_hand_over;
    }
}

/* State after the hand-over: steps both heroes, and once hero B's flag 0x20 is set, switches hero B's
 * sprite to action 0xA when it is in step mode 2 or 4, turns the sprite's mode bit on and flips it
 * to face the other way, then moves on to hero_a_active_setup. */
void hero_b_after_hand_over(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(mario);
    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xA, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->sprite->oam.bits.flipX = 1;
        self->state = hero_a_active_setup;
    }
}

/* Moves hero A until its motion is done. Then hero A plays action 8 (sprite 0x2033) and hero B
   plays action 0x10 (sprite 0x2062), no longer mirrored. Hero A sets off at speed 0x180 toward its
   data target, offset by (0x10, 0x18, 8), and hero_b_take_a_position takes over. */
void hero_a_active_setup(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;
    s32 x;
    s32 y;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 8, 0x2033, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0x10, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        luigi->sprite->oam.bits.flipX = 0;
        if (ACTOR_ACTIVE(mario))
        {
            data = mario->part;
            x = data->homeX / 0x100 + 0x10;
            y = data->homeY / 0x100 + 0x18;
            place_targets(mario, x, y, data->homeZ / 0x100 + 8, -1);
            set_motion_start(mario, 0x180);
        }
        self->state = hero_b_take_a_position;
    }
}

/* Hero B rides along with hero A (same x and y) while A moves. When A's motion is done (sound 0x2B), A is
   placed at its target and jumps (peak 0x20 above it, offsets 0x500) into action 5; hero B (sound 0x38)
   plays action 0x11 with sprite 0x2062 and waits in hero_b_visible_place. */
void hero_b_take_a_position(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    step_motion(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    if (mario->flags.motion.done)
    {
        play_sound(0x2b, -1);
        if (ACTOR_ACTIVE(mario))
        {
            data = mario->part;
            place_targets(mario, HOME_PX(data), -1);
            mario->arcHeight = mario->part->homeZ / 0x100 + 0x20;
            set_motion_offsets(mario, 0x500);
        }
        if (ACTOR_ACTIVE(mario))
        {
            mario->state = NULL;
            start_action_5(mario);
        }
        self = luigi;
        play_sound(0x38, -1);
        if (ACTOR_ACTIVE(self))
        {
            sprite_set_action(self, 0x11, 0x2062, 0);
            self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->drawGroup = 0;
        luigi->drawDepth = 0;
        self->state = hero_b_visible_place;
    }
}

/* Waits for hero B's animation (action 0x11) to finish. Then hero B is placed at its data target
   and jumps (peak 0x20 above it, offsets 0x500) into action 5, like hero A in
   hero_b_take_a_position. */
void hero_b_visible_place(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *data;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
            luigi->arcHeight = luigi->part->homeZ / 0x100 + 0x20;
            set_motion_offsets(luigi, 0x500);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->state = NULL;
            start_action_5(luigi);
        }
    }
}

/* Links the partner to hero B: a partner already on the ground joins at once
   (hero_a_join_partner_next). Spawns effect 0x5DF at hero B, gives it action 4, starts an
   8-frame progress and moves on to hero_b_follow_partner. */
void link_partner_and_hero_b(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    target->work.partner.joined = 1;
    if (target->baseZ == 0 && ACTOR_ACTIVE(target))
    {
        target->state = hero_a_join_partner_next;
    }
    effect_spawn_at(0x5DF, POS_PX(luigi), luigi);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 4, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    if (ACTOR_ACTIVE(luigi))
    {
        START_PATH(luigi, 8);
    }
    self->state = hero_b_follow_partner;
}

/* Hero B follows the partner: the partner may join when it is low enough, hero B is placed on the
   partner's target and takes its pose, hero A gets its jitter, then the timer decides the next state. */
void hero_b_follow_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s16 count;
    s32 jitterX;
    s32 jitterY;
    s32 limit;

    state_stack_advance_progress(luigi);
    if (target->work.partner.joined != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        ACTOR_ACTIVE(target))
        target->state = hero_a_join_partner_next;
    if (!luigi->flags.motion.done)
        return;
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY, 0,
                      -1);
        luigi->arcHeight = 0x20;
        set_motion_offsets(luigi, 0x600);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_JUMP);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 6, 0x2025, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    count = TIMING_COUNT(mario);
    if ((u16)count <= 2)
    {
        mario->dy = gHandOverJitterStart[count][0];
        mario->dh = gHandOverJitterStart[TIMING_COUNT(mario)][1];
    }
    else
    {
        const s8 *range = gHandOverDriftRange;

        if (range[0] < range[2])
            jitterX = range[0] + rand_below(range[2] - range[0], mt19937_next());
        else
            jitterX = range[2] + rand_below(range[0] - range[2], mt19937_next());
        mario->dy = jitterX;
        if (range[1] < range[3])
            jitterY = range[1] + rand_below(range[3] - range[1], mt19937_next());
        else
            jitterY = range[3] + rand_below(range[1] - range[3], mt19937_next());
        mario->dh = jitterY;
    }
    mario->u.timing++;
    limit = gHandOverLimitTable[gWorld->turnFlags.bits.brosLevel];
    if (limit != 0 && limit <= TIMING_COUNT(mario))
    {
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_active_place_and_finish;
    }
    else
        self->state = hero_b_step_and_release;
}

/* Steps hero B's motion. Once its step and progress reach ground / dhStep (14-bit fixed point), the partner
 * link is released and hero B takes its pose; while still linked, the partner moves on as soon as it is above
 * hero B. A or B skips to the active place. When hero B's motion ends, hero A gets its step rate and the pair
 * goes on to the timer step. */
void hero_b_step_and_release(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;
    u32 wideLo;
    u32 wideHi;
    u32 *link;
    s32 reached;
    s32 releaseStep;
    s32 progress;

    step_motion(luigi);
    wideLo = luigiPart->body.dhStep;
    wideHi = luigiPart->body.ground;
    releaseStep = DIV(wideHi << 14, wideLo);
    if (luigiPart->body.timer > releaseStep)
    {
        reached = FALSE;
    }
    else
    {
        progress = luigiPart->body.progress;
        reached = TRUE;
        if (progress < releaseStep)
            reached = FALSE;
    }
    link = &target->work.partner.joined;
    if (reached != FALSE)
    {
        if (*link != 0)
        {
            *link = 0;
            body_set_pose(6, luigi, 0x2E, 8);
            target->part->battleFlags.bits.staysUp = 0;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_FALL);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    if (*link != 0 && target->baseZ < (luigi->posZ + luigi->ofsZ) && ACTOR_ACTIVE(target))
        target->state = hero_a_join_partner_next;
    if ((gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        if (ACTOR_ACTIVE(self))
            self->state = hero_b_active_place_and_finish;
        play_sound(0xD0, -1);
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, -1, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 0xC);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_pair_timer_step_06f0;
    }
}

/* Hero pair timer step: frame and layer values at the marks of hero A's step, hero A's pose on the
   A key, the timer phase, then the next states of both heroes. */
void hero_pair_timer_step_06f0(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 markA;
    s32 markA2;
    s32 markB;
    s32 rate;
    s32 lower;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    markA = 0x4000;
    markB = 0x4000;
    state_stack_advance_progress(mario);
    rate = mario->motionStart;
    lower = markA - rate * 12;
    markA += rate * mario->dy;
    markA2 = markA;
    markB += rate * mario->dh;

    if (mario->progress < markB)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, lower, 25, mario, luigi, target);
        PRESS_WINDOW(mario, markA, markB, mario, A_BUTTON, -0x18, 0, 1, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, markB, mario, A_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(mario);
    if (tmode != TIMING_PENDING && step_in_window(mario, markA2, markB) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_a_effect_link_rate_next);
        return;
    }

    if (step_reached(mario, markA) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 1, 0x2025, 0);
        mario->sprite->flags.bits.mode = ANIM_LOOP;
    }

    if (!mario->flags.motion.done)
        return;

    target->work.partner.joined = 0;
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xF, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
        luigi->state = hero_b_start_anim_f;
    self = mario;
    if (ACTOR_ACTIVE(self))
    {
        sprite_set_action(self, 9, 0x2024, 0);
        self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_visible_place_finish;
}

/* Once hero A's sprite is visible, walks hero A back to its home spot (its data's target, in 1/256
   pixels), gives it its idle action facing along its span, and clears its state to enter the finish
   rebuild. */
void hero_a_visible_place_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Steps hero B's motion. When it ends, the partner link is released and each hero in turn walks back
   to its home spot (its data's target, in 1/256 pixels), takes its idle action facing along its span,
   and clears its state to enter the finish rebuild. */
void hero_b_active_place_and_finish(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        play_sound(0x2E, -1);
        target->work.partner.joined = 0;
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* If hero B is active, starts its animation 0xF and holds the last frame; then the body moves on to
 * hero_b_shift_place_pose_next. */
void hero_b_start_anim_f(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xF, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_b_shift_place_pose_next;
}

/* One step of a hero's end-of-action state: steps its motion, and once its flags bit 5 is set the
 * body clears its own state and hands its partner over to owner_take_link_state. */
void step_end_and_partner_next(struct Actor *self)
{
    struct Actor *target = self->target;

    step_motion(self);
    if (self->flags.motion.done)
    {
        self->state = NULL;
        target->state = owner_take_link_state;
    }
}

/* Waits for hero B's current animation to finish. Then, if hero B is in mode 2 or 4 (active),
 * it takes sprite action 0xE with image 0x2062 and drops out of its sprite mode, and this
 * hero moves on to hero_b_place_last_pose. */
void hero_b_wait_visible_anim_e(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xE, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_place_last_pose;
    }
}

/* Hero B's closing effect: sets slot 0x2E to -1, spawns effect 0x1E at hero B's position in whole
 * pixels, and clears its state so the body has no further step. */
void hero_b_fx_and_end(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x2E, -1);
    effect_spawn_at(0x1E, POS_PX(luigi), luigi);
    luigi->state = NULL;
}

/* Waits for hero A's sprite to become visible. Then, if hero A is in mode 2 or 4, plays action 6 and clears
 * the sprite's mode, and hands the body on to hero_pair_place_finish_a_sprite. */
void hero_a_wait_visible_anim_33(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 6, 0x2033, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_pair_place_finish_a_sprite;
    }
}

/* Sets slot 0x38 to -1 through play_sound. While hero B is in an active mode, plays action 0xC (animation
 * 0x2062) with sprite mode 1. Then clears hero B's drawGroup/drawDepth offsets and moves this body on to
 * hero_b_sprite_place_mirror. */
void hero_b_anim_c_then_clear(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x38, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0xC, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    self->state = hero_b_sprite_place_mirror;
}

/* Waits until hero A's sprite is visible. If hero A's mode is 2 or 4 (mode & 6), it plays action 4 with
 * animation 0x2024 and holds the sprite on its last frame. Then the body moves on to
 * hero_a_sprite_place_partner. */
void hero_a_wait_visible_anim_24(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 4, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_sprite_place_partner;
    }
}

/* Hero B's active effect: steps its motion and, once flag 0x20 is set (motion finished), sets slot 0x2E
 * to -1, spawns effect 0x1E at its position in whole pixels, and moves this body on to
 * hero_pair_place_finish_b_sprite. */
void hero_b_active_fx(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        self->state = hero_pair_place_finish_b_sprite;
    }
}

/* Advances hero A's progress; once its motion-done flag (0x20) is set, sets slot 0xAF to -1, starts
   action 0x2024 when hero A is in move mode 2 or 4 (and sets the sprite's mode to 1), then hands the
   state over to hero_a_rate_anim. */
void hero_a_active_anim_24(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_rate_anim;
    }
}

/* Runs hero A's motion. Once it has ended, a hero A whose mode is 2 or 4 gets the standing action 0 back,
 * unflipped and in mode 0, and the body goes on to hero_a_rate_wait. */
void hero_a_active_anim_none(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    step_motion(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_rate_wait;
    }
}

/* Waits until the body's linked next state (partner.joined) is set, the state a partner was handed over with.
 * If there is none, clears the body's flag bit1 in the data and stops the body when its hp is 0;
 * otherwise the body moves on to that linked state. */
void owner_take_link_state(struct Actor *self)
{
    if (self->work.partner.joined == 0)
    {
        self->part->battleFlags.bits.staysUp = 0;
        if (self->part->hp == 0)
            obj_stop(self);
        else
            self->state = NULL;
    }
}

/* Starts a bros move with hero_pair_place_finish_ab. */
u32 hero_pair_setup(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pair_place_finish_ab);
    return 1;
}

/* Ends a paired move: sets world state 5 and its mode bits from two party flags, then puts each
 * hero still in body mode 2 or 4 back beside its data's target point (A at +8,+16, B at -10,-16),
 * starts its stand animation (0x2034 for A, 0x2063 for B) and finishes A's move, before handing
 * body over to hero_b_step_active_to_176c. */
void hero_pair_place_finish_ab(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *data;

    gWorld->brosMove = 5;
    /* world mode bits 6-7 from bit 0 of Luigi's flag sets 3 and 6 */
    gWorld->mode.bits.advance = (gParty->bros[1].hintHammer & 1) + (gParty->bros[1].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x88, -1);
    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        place_targets(mario, data->homeX / 0x100 + 8, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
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
    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        place_targets(luigi, data->homeX / 0x100 - 0xA, data->homeY / 0x100 - 0x10, data->homeZ / 0x100, -1);
        set_motion_start(luigi, 0x200);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 0, 0x2063, 0);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = hero_b_step_active_to_176c;
}
