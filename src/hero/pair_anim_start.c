/* Starts the pair pose and the hero A rate and move steps that lead into the pair's sprite
 * effects. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "hero/pair_anim_start.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/sprite_fx.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

/* Starts a bros move with hero_pair_place_mirror. */
s32 hero_pair_start_c(struct Actor *self)
{
    START_HERO_ATTACK(self, hero_pair_place_mirror);
    return 1;
}

/*
 * Ends a pair move: sets the world mode bits from the party flags, then, once each hero's
 * animation has ended ((mode & 6) is 2 or 4), sends hero B and hero A back to their data
 * targets (B 0x14 right and 0x10 up, A 0x14 left and 0x10 down), gives them the standing
 * pose and faces them by their span. Hero B's state is finished; this body goes on with
 * hero_a_active_anim_none.
 */
void hero_pair_place_mirror(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct ActorPart *data;

    gWorld->brosMove = 2;
    /* world mode bits 6-7 from bit 0 of Mario's flag sets 3 and 6 */
    gWorld->mode.bits.advance = (gParty->bros[0].hintHammer & 1) + (gParty->bros[0].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(0x53, -1);

    /* hero B: back to its target, standing, facing by its span, finished */
    if (ACTOR_ACTIVE(luigi))
    {
        data = luigi->part;
        place_targets(luigi, data->homeX / 0x100 + 0x14, data->homeY / 0x100 - 0x10, data->homeZ / 0x100, -1);
        set_motion_start(luigi, 0x200);
    }
    HERO_REST_AND_END(luigi);

    /* hero A: back to its target, standing, facing by its span */
    if (ACTOR_ACTIVE(mario))
    {
        data = mario->part;
        place_targets(mario, data->homeX / 0x100 - 0x14, data->homeY / 0x100 + 0x10, data->homeZ / 0x100, -1);
        set_motion_start(mario, 0x200);
    }
    if (ACTOR_ACTIVE(mario))
    {
        HERO_REST_POSE(mario);
    }
    self->state = hero_a_active_anim_none;
}

/* Waits for hero B to go idle, then (if A is in one of its two walking modes, mode & 6 of 2 or 4)
   restarts A's move at rate 0x4000 / 0x10 from progress 0 and clears its active flag; this body then
   moves on to hero_a_active_anim_24. */
void hero_a_rate_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == 0)
    {
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = DIV(PATH_END, 0x10);
            mario->progress = 0;
            mario->flags.bits.absTarget = 0;
        }
        self->state = hero_a_active_anim_24;
    }
}

/*
 * Hero A state: waits for hero A's animation to finish, then (if hero A is shown, mode & 6 == 2
 * or 4) starts action 1 and a 20-frame progress run (rate 0x4000 / 20), clears the timer mode
 * and hands over to hero_a_move_ba294.
 */
void hero_a_rate_anim(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(&marioPart->body))
        {
            sprite_set_action(mario, 1, 0x2024, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            START_PATH(mario, 20);
        }
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        self->state = hero_a_move_ba294;
    }
}

/* Hero A moves: frame and layer values when the step starts, a body part and pose for hero A on
   the A key inside the step window, the timer mode at the end of the step, then the link state or
   the animations for both heroes and an effect at hero A. */
void hero_a_move_ba294(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepStart;
    s32 stepEnd;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepStart = 0;
    stepEnd = PATH_END;
    state_stack_advance_progress(mario);

    if (mario->progress < stepEnd)
    {
        mario->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(mario, stepStart, 20, mario, luigi, target);
        PRESS_WINDOW(mario, stepStart, stepEnd, mario, A_BUTTON, 0, 0, 3, 0x16, 0, mario, luigi, target);
    }
    if (TIMING_RESULT(mario) == TIMING_PENDING)
    {
        PRESS_MISSED(mario, stepEnd, mario, A_BUTTON, 0x16, 0, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(mario);
    if (timerMode != TIMING_PENDING && step_in_window(mario, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(mario, TIMING_PENDING);
        enter_state(self, hero_pair_fx_anim_a_b);
        return;
    }

    if (!mario->flags.motion.done)
        return;

    play_sound(0x7E, -1);
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 9, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 6, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    effect_spawn_at(0, POS_PX(mario), luigi);
    self->state = hero_pair_anim_start;
}

/* Hero pair state: once hero A's animation has finished, sets slot 0xAF (play_sound), starts
   A's action 2 of 0x2033 and B's action 7 of 0x2062 (each only while active, sprite mode 1) and
   goes on to hero_b_sprite_fx_partner_target. */
void hero_pair_anim_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 2, 0x2033, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 7, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_sprite_fx_partner_target;
    }
}

/* State after hero_pair_anim_start: once hero B's animation has finished, plays sound 0x7E
   (play_sound), spawns effect 0 at B's feet, switches B to action 8 of 0x2062 and sends
   it towards the partner's spot (8 to its left, height 8) at speed 0x200, then goes on to
   hero_b_active_link_partner. */
void hero_b_sprite_fx_partner_target(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x7E, -1);
        /* positions are 24.8 fixed point */
        effect_spawn_at(0, POS_PX(luigi), luigi);
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 8, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, target->baseX / 0x100 + target->ofsX - 8,
                          target->baseY / 0x100 + target->ofsY, 8, -1);
            set_motion_start(luigi, 0x200);
        }
        self->state = hero_b_active_link_partner;
    }
}

/* Moves hero B towards the partner set up by hero_b_sprite_fx_partner_target. Once the motion
   is done: slot 0x63, resets B's scale, resolves B's contact with the partner and counts it,
   spawns effect 0x6E3 at the partner (height 20) if its data has hp > 0 or staysUp,
   plays B's action 9 of 0x2062 and goes on to hero_b_sprite_place_height. */
void hero_b_active_link_partner(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct ActorPart *partnerData;
    s32 fxX;
    s32 fxY;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x63, -1);
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_AS_HAMMER |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        partnerData = target->part;
        if (partnerData->hp > 0 || partnerData->battleFlags.bits.staysUp)
        {
            fxX = target->baseX / 0x100 + target->ofsX;
            fxY = target->baseY / 0x100 + target->ofsY;
            effect_spawn_at(0x6E3, fxX, fxY, 20, target);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 9, 0x2062, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_b_sprite_place_height;
    }
}

/* State after hero_b_active_link_partner: once hero B's animation has finished, sends B on a hop to
   12 px left of its own spot (height its z + 4, motion 0x500), plays action 0 of 0x2005 and goes on
   to hero_b_active_fx, which waits for the landing. */
void hero_b_sprite_place_height(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 0xC, luigi->baseY / 0x100 + luigi->ofsY,
                          0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 4;
            set_motion_offsets(luigi, 0x500);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, 0x2005, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_active_fx;
    }
}

/* Once hero B's animation has finished, sends each active hero (B first, then A) back to its home
   spot, gives it its idle pose facing along its span, and hands it to enter_finish_rebuild. */
void hero_pair_place_finish_b_sprite(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        HERO_REST_AND_END(luigi);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Hero pair state: hero A (while active) plays action 2 with animation 0x2024 and hero B action 1
   with 0x2062, both in sprite mode 1; spawns effect 0x2FE6 owned by hero B at hero A's position
   moved 24 px in x and height, then goes on with hero_a_wait_visible_anim_24. */
void hero_pair_fx_anim_a_b(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 2, 0x2024, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (ACTOR_ACTIVE(luigi))
    {
        sprite_set_action(luigi, 1, 0x2062, 0);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    effect_spawn_at(0x2FE6, mario->posX / 0x100 + 0x18, mario->posY / 0x100, mario->posZ / 0x100 + 0x18,
                    luigi);
    self->state = hero_a_wait_visible_anim_24;
}
