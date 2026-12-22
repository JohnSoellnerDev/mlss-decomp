/* Pair arrival: hero B walks in beside its partner, hero A jumps onto B's head and both heroes
 * settle. */

#include "global.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_arrive.h"
#include "hero/place_actions.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Where on the jump's arc (in progress units, 0x4000 = landing) the mark at total out of dist is. */
static inline s32 arc_mark(s32 dist, s32 total)
{
    return DIV(total << 14, dist);
}

/* Starts a bros move with hero_pair_place_offset. */
u32 pair_arrive_hero_pair_start_b(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pair_place_offset);
    return 1;
}

/* Sets up both heroes after a pair placement: flags the party bits into the world mode, places
 * each hero that is in a placed state at its target (heroA offset +8/+16, heroB offset -20/-16),
 * starts its motion, picks the stand or pose animation and mirror flag, then hands heroB to its
 * stop-animation state. */
void hero_pair_place_offset(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *data;

    gWorld->brosMove = 4;
    gWorld->mode.bits.advance = (gParty->bros[1].hintJump & 1) + (gParty->bros[1].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        place_targets(mario, data->homeX / 0x100 + 8, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
        set_motion_start(mario, 0x300);
    }

    HERO_REST_AND_END(mario);

    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        place_targets(luigi, data->homeX / 0x100 - 0x14, data->homeY / 0x100 - 0x10, data->homeZ / 0x100, -1);
        set_motion_start(luigi, 0x400);
    }

    if (ACTOR_ACTIVE(luigi))
    {
        HERO_REST_POSE(luigi);
    }

    self->state = hero_b_stop_anim;
}

/* Step 16 of hero B's sequence: once hero A has no state set (state 0), B's drawn body gets a new rate of 0x4000 / 0x10
   and progress 0, its motion-done flag is cleared, and B moves on to hero_b_advance_anim. */
void hero_b_begin_step_16(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->motionStart = DIV(PATH_END, 0x10);
            luigi->progress = 0;
            luigi->flags.bits.absTarget = 0;
        }
        self->state = hero_b_advance_anim;
    }
}

/* Once hero B's sprite has finished its animation: sets B's standing animation (SPRITE_MARIO if its data has no
   pose, else SPRITE_LUIGI) when B is on the field or in mode 4, then moves on to hero_b_go_to_a_target. */
void hero_b_anim_on_sprite(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_WIND_UP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_go_to_a_target;
    }
}

/* Once hero B's animation is done: plays sound 0x2B and sends B in a jump (action 5) at height 0x40
 * to hero A's target plus A's offset, then waits in hero_b_step_window_4008. */
void hero_b_go_to_a_target(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    u16 jumpHeight;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY, 0x3C,
                          -1);
            jumpHeight = 0x40;
            luigi->arcHeight = jumpHeight;
            set_motion_offsets(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_window_4008;
    }
}

/*
 * Hero B's step window: each frame it steps hero B and, when its arc mark is reached, clears
 * sound 0x88 and resets hero A's action. While the window is open (progress between lead4 and
 * end) it waits for a held key (keys bits 1-2) to pick a pose and play the pair frames; the
 * timer's high nibble records the choice and sets the next state (hero_b_go_to_a_speed or
 * hero_a_place_at_b). Once motion is done it aims hero B at hero A and moves to hero_b_step_scaled.
 */
void hero_b_step_window_4008(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 rate;
    s32 leadFar;
    s32 leadMid;
    s32 nearEdge;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    step_motion(luigi);
    if (arc_mark_reached(&luigiPart->body))
    {
        play_sound(0x88, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0x2031, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }
    rate = luigi->motionStart;
    leadFar = rate * -8 + PATH_END;
    leadMid = PATH_END - rate * 4;
    nearEdge = leadMid;
    end = rate * 10 + PATH_END;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        if (step_reached(luigi, leadFar))
        {
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_30(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            sprite_objects_draw_obj_tiles(0x4C, 0xC);
        }

        if (step_in_window(luigi, leadMid, end))
        {
            set_body_part(luigi, 2, 0x18, 0, 0);
            if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
                set_body_part(mario, 1, 0x18, 0, 0);
            else if (gWorld->mode.bits.advance == ADVANCE_HINT)
                set_body_part(mario, 0xFF000000, 0x18, 0, 0);

            if (gWorld->mode.bits.advance != ADVANCE_NONE && (gSys.keys[1].pressed & 1) != 0)
            {
                body_set_pose(7, mario, 0x2E, 0);
                obj_free_parts(luigi);
                obj_free_parts(mario);
                press_mark_a_done();
                if (!press_b_open())
                {
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                }
                SET_TIMING_RESULT(luigi, TIMING_OTHER_BUTTON);
            }
            else if ((gSys.keys[1].pressed & 2) != 0)
            {
                body_set_pose(3, luigi, 0x2E, 0);
                obj_free_parts(luigi);
                obj_free_parts(mario);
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
            if (step_reached(luigi, end))
            {
                press_mark_b_done();
                SET_TIMING_RESULT(luigi, TIMING_MISSED);
                body_speed_reset(mario, luigi, target);
                display_flush();
                obj_free_parts(luigi);
                obj_free_parts(mario);
            }
            else if (luigi->progress <= end && (gSys.keys[1].pressed & 3) != 0)
            {
                press_mark_b_done();
                if (!press_a_open())
                {
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    obj_free_parts(mario);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                    body_set_pose(6, luigi, 0x2E, 0);
                }
            }
        }
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, nearEdge, end))
    {
        if (tmode == TIMING_HIT)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, hero_b_go_to_a_speed);
            return;
        }
        if (tmode == TIMING_OTHER_BUTTON)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, hero_a_place_at_b);
            return;
        }
    }

    if (step_reached(luigi, leadMid))
    {
        set_cur_flags_both(0x40000000);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }
    if (step_reached(luigi, end))
        set_cur_flags_both(0x40000000);

    if (luigi->flags.motion.done)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY,
                          mario->baseZ / 0x100 + mario->ofsZ - 12, -1);
            set_motion_speed_aux(luigi, 0, 0x33);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_FALL);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_scaled;
    }
}

/* Moves hero B down onto hero A's head: while B is below A's top (A's ofsZ), A's sprite is squashed
 * to B's height (scale 0x100 = full size, sound 0x7C when it starts). Once B's motion is done, B
 * takes pose 4 and goes on to hero_b_go_to_partner_height. */
void hero_b_step_scaled(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 bZ;
    s32 aTop;

    step_motion_scaled(luigi);
    bZ = luigi->posZ / 0x100;
    aTop = mario->ofsZ;
    if (bZ < aTop)
    {
        if (mario->sprite->scaleY == 0x100)
            play_sound(0x7C, -1);
        mario->sprite->scaleY = DIV(bZ << 8, aTop);
    }
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_WIND_UP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_go_to_partner_height;
    }
}

/* Once hero B's animation is done: plays sound 0x2B and sends B in a jump (action 5) to its partner's
 * target, arcing a bit above the partner's top (its ofsZ, or the frame height of a non-hero partner). */
void hero_b_go_to_partner_height(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 t;
    s32 height;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          target->baseZ / 0x100 + target->ofsZ, -1);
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
            /* the arc's extra height: 3600 / (height^2 / 64 + 60) */
            t = DIV(0xE10, (height * height) / 64 + 0x3C);
            height += t;
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x600);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_partner_height_4c48;
    }
}

/* Steps hero B's partner-height move. Hero B's motion advances each frame; at the trigger steps it draws
 * the frames, and a key press inside the window (or reaching its end) starts the contact action. Once the
 * motion is done, both heroes get their sprite actions, mirror flags and poses back. */
void hero_b_partner_height_4c48(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Actor *target;
    s32 endStep;
    s32 fullStep;
    s32 rate;
    s32 lead10;
    s32 lead7;
    u32 hit;
    s32 linkResult;
    s32 progress;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    endStep = 0x4000;
    fullStep = 0x4000;
    step_motion(luigi);
    rate = luigiPart->body.motionStart;
    lead10 = endStep - rate * 10;
    lead7 = endStep + rate * -7;
    endStep += rate * 5;

    if (luigi->progress < endStep)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead10, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, lead7, endStep, luigi, B_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, endStep, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);

    if (timerMode != TIMING_PENDING && step_in_window(luigi, fullStep, endStep))
    {
        if (timerMode > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
            luigi->statusExtra = 0x100;
        }
        else
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
            luigi->statusExtra = 0x100;
        }
        linkResult = resolve_contact_action(luigi, target, 0, 0, hit);
        luigi->count++;
        if (!(hit & HIT_PIERCES) && linkResult == 1)
        {
            obj_slot_update(luigi);
            return;
        }
        if (timerMode > TIMING_MISSED)
            effect_spawn_at(0x2E10, POS_PX(luigi), target);
        else
            effect_spawn_at(0x6E3, POS_PX(luigi), target);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        luigi->flags.bits.absTarget = 1;
    }

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 8;
        if (mario->sprite->scaleY > 0x100)
            mario->sprite->scaleY = 0x100;
    }

    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    if (step_reached(luigi, PATH_END))
    {
        play_sound(0x55, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 6, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    if (luigi->flags.motion.done)
    {
        struct ActorPart *data;

        HERO_RETURN_HOME(mario, 0x300);
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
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
    }
}

/* Actor.mode bits 1-2 are 2 or 4 while the body is on the field */

/*
 * Sends hero B, from standstill and speeding up (accel 0xB3), to hero A's target point plus
 * hero A's offsets, 0x10 below hero A's height, in action 6. Then hands over to
 * hero_b_step_scaled_flags.
 */
void hero_b_go_to_a_speed(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* mode bits 1-2 are 2 or 4 while the self is on the field */
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, mario->baseX / 0x100 + mario->ofsX, mario->baseY / 0x100 + mario->ofsY,
                      mario->baseZ / 0x100 + mario->ofsZ - 0x10, -1);
        set_motion_speed_aux(luigi, 0, 0xB3);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        /* pose -1 and -2 pick each hero's own sprite set */
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = hero_b_step_scaled_flags;
}

void hero_b_step_scaled_flags(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 z;
    s32 ofsZ;
    s32 limitA = 0x4000;
    s32 limitB = 0x4000;

    step_motion_scaled(luigi);
    z = luigi->posZ / 0x100;
    ofsZ = marioPart->body.ofsZ;
    if (z < ofsZ)
    {
        if (mario->sprite->scaleY == 0x100)
        {
            play_sound(0x7C, -1);
            if (ACTOR_ACTIVE(luigi))
            {
                sprite_set_action(luigi, 1, 0x2060, 0);
                luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
        }
        mario->sprite->scaleY = DIV(z << 8, ofsZ);
    }
    if (step_reached(luigi, limitA))
        set_cur_flags_both(0x40000000);
    if (step_reached(luigi, limitB))
        set_cur_flags_both(0x40000000);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2F7D, POS_PX(luigi), luigi);
        self->state = hero_b_go_to_partner_height_2;
    }
}

/*
 * Once hero B's animation has finished: plays sound 0x2B and sends hero B on a
 * high arc onto its target (higher the higher the target stands), in its jump
 * pose, then hands over to hero_b_arrive_59a8.
 */
void hero_b_go_to_partner_height_2(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 term;
    s32 height;

    /* sprite flags bit 3: the animation has finished */
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          target->baseZ / 0x100 + target->ofsZ, -1);
            /* the target's own self uses its offset, a part its current frame */
            if (target == &target->part->body)
            {
                height = target->ofsZ;
            }
            else
            {
                find_frame_entry(target, 0);
                height = target->boxMaxZ;
            }
            /* + targetZ / 0x100 */
            height += target->baseZ / 0x100;
            /* the jump's peak: the target's height plus 10000 / (height^2 / 0x40 + 100) */
            term = DIV(0x2710, (height * height) / 64 + 0x64);
            height += term;
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x600);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_arrive_59a8;
    }
}

/* step_reached without the clamps, for a mark already in range. */
static inline u8 step_reached_in_range(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (a->timer > x)
    {
        r = 0;
        goto done;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
    r = 0;
done:
    return r;
}

void hero_b_arrive_59a8(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 rate;
    s32 lead4;
    s32 near;
    s32 lead2;
    s32 end;
    s32 tmode;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    step_motion(luigi);

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY > 0xFF)
        {
            mario->sprite->scaleY = 0x100;
            if (ACTOR_ACTIVE(&marioPart->body))
            {
                place_targets(mario, ((target->baseX + mario->baseX) / 0x100 + target->ofsX) / 2,
                              ((target->baseY + mario->baseY) / 0x100 + target->ofsY) / 2, 0, -1);
                set_motion_start(mario, 0x400);
            }
            HERO_REST_AND_END(mario);
        }
    }

    if (step_reached_in_range(luigi, arc_mark(luigi->dhStep, luigi->ground)) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    end = DIV(luigi->ground << 14, luigi->dhStep);
    rate = luigi->motionStart;
    lead4 = end - rate * 4;
    near = end - rate * 2;
    lead2 = near;
    end += rate * 10;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead4, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, near, end, mario, A_BUTTON, 0, -0x22, 1, -0x16, -0x22, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, mario, A_BUTTON, -0x16, -0x22, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, lead2, end) && tmode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, hero_a_anim_by_pose);
        return;
    }

    if (step_reached(luigi, near) && ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 1, 0x2031, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }

    if (luigi->progress >= end)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_done_6274;
    }
}

void hero_b_step_done_6274(struct Actor *self)
{
    s32 end;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 rate;
    s32 lead10;
    s32 lead7;
    s32 full;
    s32 tmode;
    u32 hit;
    s32 link;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    step_motion(luigi);

    if (step_reached(luigi, end))
    {
        play_sound(0x55, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 7, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    rate = luigi->motionStart;
    lead10 = rate * -10 + PATH_END;
    lead7 = rate * -7 + PATH_END;
    full = PATH_END;
    end = full + rate * 5;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead10, 50, mario, luigi, target);
        PRESS_WINDOW(luigi, lead7, end, luigi, B_BUTTON, 0x18, 0, 1, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end))
    {
        if (tmode > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
        }
        else
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
        }
        luigi->statusExtra = 0x100;
        link = resolve_contact_action(luigi, target, 0, 0, hit);
        luigi->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            obj_slot_update(luigi);
            return;
        }
        if (tmode > TIMING_MISSED)
            effect_spawn_at(0x2E29, POS_PX(luigi), target);
        else
            effect_spawn_at(0x6F7, POS_PX(luigi), target);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        luigi->flags.bits.absTarget = 1;
    }

    if (!luigi->flags.motion.done)
        return;

    HERO_RETURN_HOME(mario, 0x300);
    play_sound(0x2B, -1);
    if (ACTOR_ACTIVE(luigi))
    {
        place_targets(luigi, HOME_PX(luigi->part), -1);
        luigi->arcHeight = luigi->baseZ / 0x100 + 0x28;
        set_motion_offsets(luigi, 0x7CC);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        luigi->state = NULL;
        start_action_4(luigi);
    }
}

/*
 * Once hero A's animation has finished: spawns effect 0x2FAC at hero A and sends it (speed 0x600)
 * to hero B's target point plus hero B's x/y offsets, at ground height, in action 5. Then hands
 * over to hero_pair_anim_set.
 */
void hero_a_go_to_b_target(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* sprite flags bit 3: the animation has finished */
    if (mario->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x2FAC, POS_PX(mario), mario);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, luigi->baseX / 0x100 + luigi->ofsX, luigi->baseY / 0x100 + luigi->ofsY,
                          luigi->baseZ / 0x100, -1);
            set_motion_speed_aux(mario, 0x600, 0);
        }
        if (ACTOR_ACTIVE(mario))
        {
            /* pose -1 and -2 pick each hero's own sprite set */
            HERO_SET_ACTION(mario, HERO_JUMP);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_anim_set;
    }
}

/*
 * Moves hero A on towards hero B's target. Once it arrives: plays sound 0xAE, puts both heroes
 * (those on the field) in action 2 (hero A anim 0x2031, hero B 0x2060), then hands over to
 * hero_b_go_to_partner_aux.
 */
void hero_pair_anim_set(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion_scaled(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0xAE, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 2, 0x2031, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 2, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_go_to_partner_aux;
    }
}

/*
 * Once hero B's animation has finished: plays sound 0xA7 and sends hero B, from standstill and
 * speeding up (accel 0x200), to the target's point plus its offsets. Then hands over to
 * hero_b_step_to_partner_6da0.
 */
void hero_b_go_to_partner_aux(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    /* sprite flags bit 3: the animation has finished */
    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xA7, -1);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
                          target->baseZ / 0x100 + target->ofsZ, -1);
            set_motion_speed_aux(luigi, 0, 0x200);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_to_partner_6da0;
    }
}

/* step_reached with the early exit going straight to the end. */
static inline u8 step_reached_2(struct Actor *a, s32 x)
{
    u32 r;
    s32 t;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (a->timer > x)
    {
        r = 0;
        goto done;
    }
    t = a->progress;
    r = 1;
    if (t >= x)
        goto done;
    r = 0;
done:
    return r;
}

void hero_b_step_to_partner_6da0(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 near;
    s32 full;
    s32 rate;
    s32 lead10;
    s32 tmode;
    u32 hit;
    s32 link;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    near = PATH_END;
    lead10 = 0x4000;
    end = PATH_END;
    step_motion_scaled(luigi);
    mario->posX = luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;

    if (step_reached(luigi, end))
    {
        play_sound(0x55, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 3, 0x2031, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 3, 0x2060, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }
    if (step_reached_2(luigi, near))
        set_cur_flags_both(0x40000000);
    if (step_reached(luigi, end))
        set_cur_flags_both(0x40000000);
    gWorld->brosFlags.bits.bothReturn = 1;

    rate = luigi->motionStart;
    lead10 = -(rate * 10) + 0x4000;
    near = PATH_END - rate * 6;
    end = rate * 6 + PATH_END;
    full = PATH_END;

    if (luigi->progress < end)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, lead10, 30, mario, luigi, target);
        PRESS_WINDOW(luigi, near, end, luigi, B_BUTTON, 0x18, 0, 2, -0x2A, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, end, luigi, B_BUTTON, -0x2A, 0, mario, luigi, target);
    }
    tmode = TIMING_RESULT(luigi);

    if (tmode != TIMING_PENDING && step_in_window(luigi, full, end))
    {
        if (tmode > TIMING_MISSED)
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(5) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
            luigi->statusExtra = 0x100;
        }
        else
        {
            hit = HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_STEP(4) | HIT_AS_JUMP | HIT_REACHES |
                  HIT_LANDS_ON | HIT_POPUP_ON_BODY;
            luigi->statusArg.bits.value = 0;
            luigi->statusExtra = 0x100;
        }
        link = resolve_contact_action(luigi, target, 0, 0, hit);
        luigi->count++;
        if (!(hit & HIT_PIERCES) && link == 1)
        {
            obj_slot_update(luigi);
            return;
        }
        if (tmode > TIMING_MISSED)
            effect_spawn_at(0x2E47, POS_PX(luigi), target);
        else
            effect_spawn_at(0x70B, POS_PX(luigi), target);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        luigi->flags.bits.absTarget = 1;
    }

    gWorld->brosFlags.bits.bothReturn = 0;
    if (luigi->flags.motion.done)
        self->state = hero_pair_settle;
}

/* Once hero B's sprite has flag 8 set, each active hero jumps back to its home position (an arc 0x28 above
 * it, duration 0x7CC) and starts action 4; sound 0x2B plays in between. */
void hero_pair_settle(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, HOME_PX(mario->part), -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x28;
            set_motion_offsets(mario, 0x7CC);
        }
        if (ACTOR_ACTIVE(mario))
        {
            mario->state = NULL;
            start_action_4(mario);
        }
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, HOME_PX(luigi->part), -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x28;
            set_motion_offsets(luigi, 0x7CC);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            luigi->state = NULL;
            start_action_4(luigi);
        }
    }
}
