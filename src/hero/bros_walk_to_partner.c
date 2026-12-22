/* Hero A and B walking and jumping onto their partner's target, with the landing poses and the
 * body fall. */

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
#include "hero/bros_walk_to_partner.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "hero/world_mode.h"
#include "hero/body_steps.h"
#include "actor/actor_candidates.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* An orbiting body keeps its angle in targetX (8.8 fixed point, 256 = a full turn), its angular
   speed in targetY and its radius in targetZ. */

/* Starts a bros move with hero_pose_and_fx. */
u32 pair_heroes_with_partner(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pose_and_fx);
    return 1;
}

/*
 * Cutscene step: sets the body's playback speed from its status (STATUS_HEAVY: 0x199
 * with sprite frame 25, STATUS_LIGHT: 0x66 with frame 6; 0x100 is normal), spawns effect 1
 * on hero A and walks hero A to 24 px right of its data target at speed 0x300, with
 * its walk action (SPRITE_MARIO_REST with no pose, else SPRITE_LUIGI_REST) and facing the way it walks.
 * Hero A is only touched while its mode is 2 or 4. Goes on to hero_step_and_set_pose.
 */
void hero_pose_and_fx(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = 0x199;
        self->sprite->animSpeed = 0x19;
    }
    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = 0x66;
        self->sprite->animSpeed = 6;
    }
    effect_spawn_at(1, POS_PX(mario), mario);
    if (ACTOR_ACTIVE(mario))
    {
        place_targets(mario, mario->part->homeX / 0x100 + 0x18, mario->part->homeY / 0x100,
                      mario->part->homeZ / 0x100, -1);
        set_motion_start(mario, 0x300);
    }
    if (ACTOR_ACTIVE(mario))
    {
        HERO_REST_POSE(mario);
    }
    self->state = hero_step_and_set_pose;
}

/* Steps hero A's motion. When the motion has finished it, a hero whose mode is 2 or 4 (mode bits 1-2
   equal 1 or 2) gets a half-speed rate (0x4000 / 2), its progress is reset and its active flag cleared.
   The state then moves on to hero_advance_and_pose. */
void hero_step_and_set_pose(struct Actor *self)
{
    struct ActorPart *marioPart;

    marioPart = gWorld->slots[SLOT_MARIO];
    step_motion(&marioPart->body);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(&marioPart->body, 2);
        }
        self->state = hero_advance_and_pose;
    }
}

/* Advances hero A's state progress. Once hero A has its move flag set, it poses
 * hero A for the hand-off (image SPRITE_MARIO if its data has no pose, else SPRITE_LUIGI),
 * switches it to sprite mode 1 when it is in a mode-2 or mode-4 state, and sends
 * the calling body on to hero_a_move_to_partner_target. */
void hero_advance_and_pose(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            HERO_SET_ACTION(mario, HERO_WIND_UP);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_move_to_partner_target;
    }
}

/*
 * Once hero A's animation has finished: plays sound 0x2B and sends hero A on an
 * arc onto its target (higher the higher the target stands), in its jump pose,
 * then hands over to hero_a_move_to_partner_step.
 */
void hero_a_move_to_partner_target(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 height;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    /* sprite flags bit 3: the animation has finished */
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(mario))
        {
            place_targets(mario, target->baseX / 0x100 + target->ofsX, target->baseY / 0x100 + target->ofsY,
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
            height += target->baseZ / 0x100;
            /* the jump's peak: the target's height plus 0x5A4 / (height^2 / 0x40 + 0x26) */
            height += DIV(0x5A4, (height * height) / 0x40 + 0x26);
            mario->arcHeight = height;
            set_motion_offsets(mario, 0x680);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_JUMP);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        mario->u.dx &= 0xFFF;
        self->state = hero_a_move_to_partner_step;
    }
}

void hero_a_move_to_partner_step(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *target;
    s32 lo;
    s32 end;
    s32 hi;
    s32 rate;
    s32 result;
    s32 tmode;
    s32 x;
    s32 dx;
    s32 dy;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    target = self->target;
    lo = 0x4000;
    end = PATH_END;
    step_motion(mario);
    rate = marioPart->body.motionStart;
    lo -= rate * 8;
    hi = rate * 4 + end;
    if (marioPart->body.progress < hi)
        marioPart->body.flags.bits.absTarget = 0;
    if (marioPart->body.u.dx >> 12 == 0)
    {
        if (step_in_window(&marioPart->body, lo, hi) && (gSys.keys[1].pressed & 1))
            mario->u.dx = (mario->u.dx & 0xFFF) | 0x2000;
        if (mario->u.dx >> 12 == 0)
        {
            if (step_reached(mario, hi))
            {
                press_mark_a_done();
                mario->u.dx = (mario->u.dx & 0xFFF) | 0x1000;
            }
            else if (mario->progress <= hi)
            {
                if ((gSys.keys[1].pressed & 1) != 0 || (gSys.keys[1].pressed & 3) != 0)
                {
                    press_mark_a_done();
                    if (!press_b_open())
                    {
                        mario->u.dx = (mario->u.dx & 0xFFF) | 0x1000;
                    }
                }
            }
        }
    }
    tmode = (u16)mario->u.dx >> 12;

    if (tmode != 0 && step_in_window(mario, end, hi) && tmode > 1)
    {
        mario->u.dx &= 0xFFF;
        enter_state(self, hero_a_link_when_ready);
        return;
    }
    x = lo;

    if (x < 0)
        x = 0;
    if (x > 0x7FFF)
        x = 0x7FFF;
    if (step_reached_at(mario, x))
        set_cur_flags_both(0x40000000);
    dx = mario->dhStep;
    dy = mario->ground;
    x = DIV(dy << 14, dx);
    if (step_reached_at(mario, x) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (step_reached(mario, PATH_END))
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 7, SPRITE_MARIO, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (target->baseZ > 0x800)
        {
            target->target = mario;
            if (ACTOR_ACTIVE(target))
                target->state = enter_body_speed_z_step;
        }
    }
    if (!mario->flags.motion.done)
        return;
    play_sound(0x2A, -1);
    mario->statusArg.bits.value = 0;
    mario->statusExtra = 0x100;
    result = resolve_contact_action(mario, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_STEP(0) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;
    if (result == 1)
        obj_slot_update(mario);
    else
        self->state = hero_a_arm_full_step;
}

/* Once hero A's sprite is visible and hero A is in mode 2 or 4 (the mode bits 1-2),
   sets hero A's rate to full (0x4000), clears its progress and its active flag, then
   moves body on to hero_a_advance_and_place. */
void hero_a_arm_full_step(struct Actor *self)
{
    struct ActorPart *marioPart;

    marioPart = gWorld->slots[SLOT_MARIO];
    if (marioPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            marioPart->body.motionStart = PATH_END;
            marioPart->body.progress = 0;
            marioPart->body.flags.bits.absTarget = 0;
        }
        self->state = hero_a_advance_and_place;
    }
}

/* State handler: advances hero A's progress; once it is done, hero A (if on the field) jumps to 0x2E px left
 * of its own target X/Y plus its offsets, at height 0, in an arc 0x10 above its target height (speed 0x633),
 * and hero_a_step_end_fx takes over. */
void hero_a_advance_and_place(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            place_targets(mario, mario->baseX / 0x100 + marioPart->body.ofsX - 0x2E,
                          mario->baseY / 0x100 + marioPart->body.ofsY, 0, -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x10;
            set_motion_offsets(mario, 0x633);
        }
        mario->u.dx &= 0xFFF;
        self->state = hero_a_step_end_fx;
    }
}

/*
 * State handler: moves hero A along its jump arc. In the frame the arc passes its
 * apex, hero A switches to its falling pose (action 6); once it has landed it plays
 * sound 0x2E, takes its landing pose, spawns effect 0x33 where it stands and hands
 * over to hero_pair_place_finish_t3cc.
 */
void hero_a_step_end_fx(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    step_motion(mario);
    if (arc_mark_reached(mario))
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_FALL);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    /* flags bit 5: step_motion has reached the end of the motion */
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1); /* plays sound 0x2E */
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, 0x2004, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0x33, POS_PX(mario), mario);
        self->state = hero_pair_place_finish_t3cc;
    }
}

/*
 * State handler: once hero A's sprite animation has finished, send both heroes (A first,
 * then B) walking back to the home positions stored in their BodyData at speed 0x3CC.
 * Each hero on the field gets the walk action (SPRITE_LUIGI_REST if it has a pose, else SPRITE_MARIO_REST),
 * faces the way it walks, and then hands over to the finish-rebuild state.
 */
void hero_pair_place_finish_t3cc(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        HERO_RETURN_HOME(mario, 0x3CC);
        HERO_RETURN_HOME(luigi, 0x3CC);
    }
}

/* Actor.dh when a body starts its fall: -0x1B3 in 8.8 fixed point, eased back toward 0 each frame */
#define BODY_SPEED_Z_START 0xFE4D

/* State step for hero A: a partner that is idle (no state) and higher than 0x800 is linked back to
 * this body and, while it is on the field, sent into enter_body_speed_z_step. Then it resets slot
 * 0x63, clears hero A's cc bits and puts its scale back to 0x100 (1.0), and resolves the hit
 * on the partner: while that returns 1 hero A's slot keeps updating,
 * otherwise this body goes on in hero_a_begin_step_rate6. hero_b_link_when_ready is hero B's. */
void hero_a_link_when_ready(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *target;
    s32 result;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > 0x800)
    {
        target->target = self;
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(target))
        {
            target->state = enter_body_speed_z_step;
        }
    }
    play_sound(0x63, -1);
    mario->statusArg.bits.value = 0;
    mario->statusExtra = 0x100;
    result = resolve_contact_action(mario, target, 0, 0,
                                    HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_STEP(1) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->count++;
    if (result == 1)
    {
        obj_slot_update(mario);
    }
    else
    {
        self->state = hero_a_begin_step_rate6;
    }
}

/*
 * State step for hero A, once its animation has ended: if the hero is on the field (mode bits 1-2 are 2 or
 * 4), resets its step rate to 0x4000 / 6 and its progress to 0, and clears its active flag. Then goes on to
 * hero_a_place_at_data_target.
 */
void hero_a_begin_step_rate6(struct Actor *self)
{
    struct ActorPart *marioPart;

    marioPart = gWorld->slots[SLOT_MARIO];
    if (marioPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            START_PATH(&marioPart->body, 6);
        }
        self->state = hero_a_place_at_data_target;
    }
}

/* State step for hero A: advances its progress, and once that step is done sends it, while it is on the
 * field, on an arc (peak its new target height + 0x16, motion 0x833) to the target point its data holds; then
 * hero_pair_step_and_place. */
void hero_a_place_at_data_target(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct ActorPart *data;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    state_stack_advance_progress(mario);
    if (marioPart->body.flags.motion.done)
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(mario))
        {
            /* the data's target, from 8.8 fixed point to pixels */
            data = mario->part;
            place_targets(mario, HOME_PX(data), -1);
            mario->arcHeight = mario->baseZ / 0x100 + 0x16;
            set_motion_offsets(mario, 0x833);
        }
        mario->u.dx &= 0xFFF;
        self->state = hero_pair_step_and_place;
    }
}

/*
 * State step for hero A, after its arc: steps its motion. When it has arrived (its progress reached the end
 * of the motion's ratio), hero B gets the pose and the target its data holds, and walks there. Once hero A's
 * step is done, a spark effect plays at its position and the state moves on to hero_a_end_anim_clear.
 */
void hero_pair_step_and_place(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    s32 x;
    s32 y;
    s32 z;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    step_motion(mario);
    if (arc_mark_reached(mario))
    {
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_FALL);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        HERO_RETURN_HOME(luigi, 0x400);
    }
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_LAND);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        x = mario->posX / 0x100;
        y = mario->posY / 0x100;
        z = mario->posZ / 0x100;
        effect_spawn_at(0x1E, x, y, z, mario);
        self->state = hero_a_end_anim_clear;
    }
}

/* Ends hero A's animation once its sprite reports the end: a hero in mode 2 or 4 is stopped and its sprite's
 * mirror and mode bits are cleared. Then this body's state and unk74 reset. */
void hero_a_end_anim_clear(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = NULL;
        self->drawGroup = 0;
    }
}

/* State set by enter_body_speed_z_step: the body is pushed down by speedZ (starts at -0x1B3, eased by
 * 0x26 a frame), and a partner resting at its target height is pushed down with it. Once speedZ is no
 * longer negative the body, while it is on the field, moves back (speed 0x100) to the target point its
 * data holds, then step_motion_then_end. */
void body_speed_z_step(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    self->dh += 0x26;
    if (self->dh < 0)
    {
        self->posZ += self->dh;
        if (target->baseZ == target->posZ)
        {
            target->posZ = target->baseZ + self->dh;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the self is on the field */
    if (ACTOR_ACTIVE(self))
    {
        /* the data's target, from 8.8 fixed point to pixels */
        HERO_WALK_HOME(self, 0x100);
    }
    self->state = step_motion_then_end;
}

/* Steps the body's motion. Once the motion is done (done in flags), the body leaves its state (state 0) and
 * clears drawGroup. */
void step_motion_then_end(struct Actor *self)
{
    step_motion(self);
    if (self->flags.motion.done)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}

/* Starts the fall: gives the body its starting speedZ and hands it to body_speed_z_step. */
void enter_body_speed_z_step(struct Actor *self)
{
    self->dh = BODY_SPEED_Z_START;
    self->state = body_speed_z_step;
}

/* Starts a bros move with hero_b_place_with_effect. */
u32 hero_pair_setup_pose(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_b_place_with_effect);
    return 1;
}

// Pair-pose state: sets the pose's speed and sprite frame (STATUS_HEAVY: fast, STATUS_LIGHT: slow),
// spawns effect 1 at hero B, and when hero B is in mode 2 or 4 sends it to 0x23 px right of its
// data target (speed 0x200) and starts its run animation, facing along its span. Next state:
// hero_b_begin_step_rate2.
void hero_b_place_with_effect(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct ActorPart *data;
    s32 x;
    s32 y;
    s32 z;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = 0x199;
        self->sprite->animSpeed = 0x19;
    }
    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = 0x66;
        self->sprite->animSpeed = 6;
    }
    x = luigi->posX / 0x100;
    y = luigi->posY / 0x100;
    z = luigi->posZ / 0x100;
    effect_spawn_at(1, x, y, z, luigi);
    if (ACTOR_ACTIVE(&luigiPart->body))
    {
        data = luigi->part;
        place_targets(luigi, data->homeX / 0x100 + 0x23, data->homeY / 0x100, data->homeZ / 0x100, -1);
        set_motion_start(luigi, 0x200);
    }
    if (ACTOR_ACTIVE(luigi))
    {
        HERO_REST_POSE(luigi);
    }
    self->state = hero_b_begin_step_rate2;
}

/* Steps hero B's motion. When its flag 0x20 is set, a hero in mode 2 or 4 gets a half-speed rate
 * (0x4000 / 2), its progress is reset and its active bit cleared; then the body moves on to hero_b_advance_anim4. */
void hero_b_begin_step_rate2(struct Actor *self)
{
    struct ActorPart *luigiPart;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    step_motion(&luigiPart->body);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 2);
        }
        self->state = hero_b_advance_anim4;
    }
}

/* Hero B's walk-in animation: once its motion ends, set the walk-in pose (pose -1 uses the plain action)
 * and hand over to hero_b_move_to_partner_target. */
void hero_b_advance_anim4(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_WIND_UP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_move_to_partner_target;
    }
}

/*
 * Once hero B's animation has finished: plays sound 0x2B and sends hero B on an
 * arc onto its target (higher the higher the target stands), in its jump pose,
 * then hands over to hero_b_move_to_partner_step.
 */
void hero_b_move_to_partner_target(struct Actor *self)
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
            /* the jump's peak: the target's height plus 0x6E4 / (height^2 / 0x40 + 0x2A) */
            term = DIV(0x6E4, (height * height) / 64 + 0x2A);
            height += term;
            luigi->arcHeight = height;
            set_motion_offsets(luigi, 0x680);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->u.dx &= 0xFFF;
        self->state = hero_b_move_to_partner_step;
    }
}

/*
 * Step of hero B walking to its partner: B's body moves along the step window (lo..hi around the
 * 0x4000 midpoint); the walk and the key press set the body's timer, the flags and the sprite
 * action, and when B reaches the midpoint the partner is told to come in. When B's flag 0x20 is set,
 * the contact action runs and the body moves to its next state.
 */
void hero_b_move_to_partner_step(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Actor *target;
    s32 lo;
    s32 mid;
    s32 hi;
    s32 rate;
    s32 result;
    s32 tmode;
    s32 dx;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    lo = 0x4000;
    mid = 0x4000;
    step_motion(luigi);
    rate = luigiPart->body.motionStart;
    lo -= rate * 8;
    hi = rate * 4 + mid;
    if (luigiPart->body.progress < hi)
        luigiPart->body.flags.bits.absTarget = 0;
    if (luigiPart->body.u.dx >> 12 == 0)
    {
        if (step_in_window(&luigiPart->body, lo, hi) && (gSys.keys[1].pressed & 2))
            luigi->u.dx = (luigi->u.dx & 0xFFF) | 0x2000;
        if (luigi->u.dx >> 12 == 0)
        {
            if (step_reached(luigi, hi))
            {
                press_mark_b_done();
                luigi->u.dx = (luigi->u.dx & 0xFFF) | 0x1000;
            }
            else if (luigi->progress <= hi && (gSys.keys[1].pressed & 3) != 0)
            {
                press_mark_b_done();
                if (!press_a_open())
                {
                    luigi->u.dx = (luigi->u.dx & 0xFFF) | 0x1000;
                }
            }
        }
    }
    tmode = (u16)luigi->u.dx >> 12;

    if (tmode != 0 && step_in_window(luigi, mid, hi) && tmode > 1)
    {
        luigi->u.dx &= 0xFFF;
        enter_state(self, hero_b_link_when_ready);
        return;
    }
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (step_reached(luigi, lo))
        set_cur_flags_both(0x40000000);
    if (step_reached(luigi, PATH_END))
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 7, SPRITE_LUIGI, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (target->baseZ > 0x800)
        {
            target->target = self;
            if (ACTOR_ACTIVE(target))
                target->state = enter_body_fall_with_speed;
        }
    }
    if (!luigi->flags.motion.done)
        return;
    play_sound(0x2A, -1);
    luigi->statusArg.bits.value = 0;
    luigi->statusExtra = 0x100;
    result = resolve_contact_action(luigi, target, 0, 0,
                                    HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_STEP(0) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (result == 1)
        obj_slot_update(luigi);
    else
        self->state = hero_b_arm_full_step;
}

/* Once hero B's sprite flag 8 is set: if its mode is 2 or 4, resets the step rate to 0x4000 and progress
 * to 0 and clears the active bit; then moves the body on to hero_b_advance_and_place. Mirror of
 * hero_a_arm_full_step. */
void hero_b_arm_full_step(struct Actor *self)
{
    struct ActorPart *luigiPart;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    if (luigiPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            luigiPart->body.motionStart = PATH_END;
            luigiPart->body.progress = 0;
            luigiPart->body.flags.bits.absTarget = 0;
        }
        self->state = hero_b_advance_and_place;
    }
}

/* State step for hero B: advances its progress, and once that step is done sends it, while it is on the
 * field, on an arc (peak its target height + 0x10, motion 0x600) to 0x38 pixels left of its target at ground
 * level (z 0); then hero_b_step_end_fx. */
void hero_b_advance_and_place(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    s32 x;
    s32 y;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        /* mode bits 1-2 are 2 or 4 while the self is on the field */
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            /* targetX / 0x100, rounded towards 0 */
            x = luigi->baseX / 0x100 + luigiPart->body.ofsX - 0x38;
            y = luigi->baseY / 0x100 + luigiPart->body.ofsY;
            place_targets(luigi, x, y, 0, -1);
            luigiPart->body.arcHeight = luigi->baseZ / 0x100 + 0x10;
            set_motion_offsets(luigi, 0x600);
        }
        luigi->u.dx &= 0xFFF;
        self->state = hero_b_step_end_fx;
    }
}

// State step for hero B: moves along its motion. Once the progress passes the turn point of the move it
// switches to action 6, and when the motion ends it clears slot 0x2E, switches to action 0, spawns effect
// 0x33 at its position and the next state places both heroes.
void hero_b_step_end_fx(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    step_motion(luigi);
    if (arc_mark_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2005, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        effect_spawn_at(0x33, POS_PX(luigi), luigi);
        self->state = hero_pair_place_both_finish_t399;
    }
}

// Once hero B's sprite has flag 8 set, both heroes (each only in body mode 2 or 4) are put at
// their data's target (8.8 fixed point), start moving at speed 0x399, take the standing action
// (0x2002 unposed, 0x204F posed) facing along their span, and hand over to finish_rebuild_checked.
void hero_pair_place_both_finish_t399(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        // Hero A: place at the target and start moving.
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x399);
        }
        // Standing action, mirrored when span.a >= span.b.
        HERO_REST_AND_END(mario);

        // Hero B: the same.
        HERO_RETURN_HOME(luigi, 0x399);
    }
}

/* Hero B's hit on the target (body->partner): a target that is idle and more than 8 px up is
   linked back to this body and, if it is active (mode 2 or 4), knocked down (enter_body_fall_with_speed).
   Plays sound 0x63, resets hero B's cc bits and scale and resolves the hit,
   counting it in hero B's count. Result 1 updates hero B's slot; anything else goes on to
   hero_b_begin_step_rate6. hero_a_link_when_ready is hero A's version. */
void hero_b_link_when_ready(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *target;
    s32 result;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    if (target->state == NULL && target->baseZ > 0x800)
    {
        target->target = self;
        if (ACTOR_ACTIVE(target))
        {
            target->state = enter_body_fall_with_speed;
        }
    }
    play_sound(0x63, -1);
    luigi->statusArg.bits.value = 0;
    luigi->statusExtra = 0x100;
    result = resolve_contact_action(luigi, target, 0, 0,
                                    HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_STEP(1) | HIT_AS_JUMP |
                                        HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->count++;
    if (result == 1)
    {
        obj_slot_update(luigi);
    }
    else
    {
        self->state = hero_b_begin_step_rate6;
    }
}

/* Hero B's sprite has flag 8 set: if he is in mode 2 or 4, his step starts at rate 0x4000 / 6 from progress 0,
   and his active bit is cleared. Either way the state moves on to hero_b_place_at_data_target. */
void hero_b_begin_step_rate6(struct Actor *self)
{
    struct ActorPart *luigiPart;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    if (luigiPart->body.sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            START_PATH(&luigiPart->body, 6);
        }
        self->state = hero_b_place_at_data_target;
    }
}

/* Once hero B's current step ends: if he is on the field (mode 1 or 2) he jumps back to his home point
 * (data's target, 24.8 fixed point), arcing 26 px above it, at speed 0x880. The timer's top 4 bits are
 * cleared and the state goes on with hero_pair_meet. */
void hero_b_place_at_data_target(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct ActorPart *data;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    state_stack_advance_progress(luigi);
    if (luigiPart->body.flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            data = luigi->part;
            place_targets(luigi, HOME_PX(data), -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 26;
            set_motion_offsets(luigi, 0x880);
        }
        luigi->u.dx &= 0xFFF;
        self->state = hero_pair_meet;
    }
}

/* Steps hero B along its motion. When B reaches the meeting point, both heroes switch to their
   meeting actions and hero A is placed on B's target tile (its finish state is set). Once B's flag
   0x20 is set, an effect plays at B's tile and the body moves to hero_b_release. */
void hero_pair_meet(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Actor *mario;
    s32 tileX;
    s32 tileY;
    s32 tileZ;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    step_motion(luigi);
    if (arc_mark_reached(luigi))
    {
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_FALL);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        HERO_RETURN_HOME(mario, 0x400);
    }
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_LAND);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        tileX = luigi->posX / 0x100;
        tileY = luigi->posY / 0x100;
        tileZ = luigi->posZ / 0x100;
        effect_spawn_at(0x1E, tileX, tileY, tileZ, luigi);
        self->state = hero_b_release;
    }
}

/* Releases the link on hero B: if its animation has ended, and its mode is 2 or 4 (held or stopped), resets
 * the hero's animation to action 0 and clears its mirror and sprite mode. Then clears this body's state and
 * unk74. */
void hero_b_release(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, -1, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = NULL;
        self->drawGroup = 0;
    }
}

/* State set by enter_body_fall_with_speed (twin of body_speed_z_step): the body is pushed down by
 * speedZ (starts at -0x1B3, eased by 0x26 a frame), and a partner resting at its target height is
 * pushed down with it. Once speedZ is no longer negative the body, while it is on the field, moves
 * back (speed 0x100) to the target point its data holds, then body_step_then_end. */
void body_fall_with_speed(struct Actor *self)
{
    struct Actor *target;

    target = self->target;
    self->dh += 0x26;
    if (self->dh < 0)
    {
        self->posZ += self->dh;
        if (target->baseZ == target->posZ)
        {
            target->posZ = target->baseZ + self->dh;
        }
        return;
    }
    /* mode bits 1-2 are 2 or 4 while the self is on the field */
    if (ACTOR_ACTIVE(self))
    {
        /* the data's target, from 8.8 fixed point to pixels */
        HERO_WALK_HOME(self, 0x100);
    }
    self->state = body_step_then_end;
}

/* Steps the body's motion each frame. Once its motion has reached the target, clears the body's state and
 * unk74 so it stops. */
void body_step_then_end(struct Actor *self)
{
    step_motion(self);
    if (self->flags.motion.done)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}

/* Starts the body falling: speedZ is set to -0x1B3 (0xFE4D as u16), then body_fall_with_speed eases it up
 * each frame. */
void enter_body_fall_with_speed(struct Actor *self)
{
    self->dh = 0xFE4D;
    self->state = body_fall_with_speed;
}
