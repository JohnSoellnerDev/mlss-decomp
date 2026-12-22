/* agbcc: -fno-builtin */
/* Hero B walks to its partner, hero B lands beside hero A, and hero A copies the partner
 * position and drops onto it. */

#include <string.h>
#include "global.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_to_partner.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/battle_display.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "script/slot_values.h"
#include "hero/pair_regroup.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/items.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "actor/actor_inline.h"

/* Body state: once hero B's animation ends, plays sound 0x2B and (if B is active, mode 2 or 4)
 * sends B in an arc 0x10 above its target to 0x3C px left of its target plus offsets, on the
 * ground (speed 0x600), and starts B's action 5 (art SPRITE_MARIO, or SPRITE_LUIGI when B has a pose).
 * Then goes on with hero_b_wait_ratio_then_fx. */
void hero_b_take_target_pose(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX - 0x3C,
                          luigi->baseY / 0x100 + luigi->ofsY, 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x10;
            set_motion_offsets(luigi, 0x600);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_b_wait_ratio_then_fx;
    }
}

/* Body state: steps hero B's motion. When the threshold (ratioHi << 14) / ratioLo lies between B's
 * step and progress, B (in mode 2 or 4) switches to action 6. Once B's motion sets flag 0x20, sets
 * slot 0x2E, puts B into action 8, spawns effect 0x1E at B's position and goes on with
 * pair_end_place_both_a. */
void hero_b_wait_ratio_then_fx(struct Actor *self)
{
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    s32 inRange;
    s32 ratio;
    s32 progress;
    s32 ratioLo;
    s32 ratioHi;

    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    step_motion(luigi);
    ratioLo = luigiPart->body.dhStep;
    ratioHi = luigiPart->body.ground;
    ratio = DIV(ratioHi << 14, ratioLo);
    if (luigiPart->body.timer <= ratio)
    {
        progress = actor_progress(&luigiPart->body);
        inRange = 1;
        if (progress >= ratio)
            goto in_range_done;
    }
    inRange = 0;
in_range_done:
    if (inRange && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_LAND);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        /* positions are 24.8 fixed point */
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        self->state = pair_end_place_both_a;
    }
}

/*
 * Hero pair state: once hero B's sprite has finished its animation, clears slot 0x53 and, for hero B and then
 * hero A (each only in mode 2 or 4), sends the hero to its data's target position (8.8 fixed point, speed
 * 0x400), sets the standing action (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose), faces it
 * along its span, clears its sprite mode and hands it to enter_finish_rebuild.
 */
void pair_end_place_both_a(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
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

/* Once hero B's animation is done: hero B jumps to 0x20 pixels beside hero A and hero A jumps onto
   hero B's head (0x18 above it), each only while still in play; hero B then plays action 1 and the
   state goes on to hero_b_step_reach_13a4. */
void hero_pair_place_b_beside_a(struct Actor *self)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            place_targets(luigi, mario->baseX / 0x100 + marioPart->body.ofsX + 0x20,
                          mario->baseY / 0x100 + marioPart->body.ofsY, 0, -1);
            luigiPart->body.arcHeight = luigi->baseZ / 0x100 + 0x20;
            set_motion_offsets(luigi, 0x399);
        }
        if (ACTOR_ACTIVE(mario))
        {
            u16 arcHeight;

            place_targets(mario, luigi->baseX / 0x100 + luigi->ofsX, luigi->baseY / 0x100 + luigi->ofsY,
                          luigi->baseZ / 0x100 + 0x18, -1);
            arcHeight = 0x20;
            mario->arcHeight = arcHeight;
            set_motion_offsets(mario, 0x600);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 1, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_b_step_reach_13a4;
    }
}

/* Hero B's step, while the mode bits 6-7 are set: the step ends at ratioHi * 0x4000 / ratioLo, and inside
   the window before that end the A/B keys (both 0xFF000001 and 3) set hero B's timing (mode 2) and the
   pose of hero A. Once hero B's flag 0x20 is set, both heroes' targets are placed, their animations
   started and both bodies go on in enter_finish_rebuild. */
void hero_b_step_reach_13a4(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepEnd;
    s32 windowLo;
    s32 rate;
    s32 lead4;
    s32 windowLo2;
    s32 timingMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    target = self->target;
    windowLo = PATH_END;
    windowLo2 = PATH_END;
    stepEnd = PATH_END;
    step_motion(luigi);
    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        stepEnd = DIV(luigiPart->body.ground << 14, luigiPart->body.dhStep);
        rate = luigiPart->body.motionStart;
        lead4 = stepEnd - (rate << 2);
        windowLo = stepEnd - (rate << 1);
        windowLo2 = windowLo;
        stepEnd += rate * 6;

        if (luigi->progress < stepEnd)
            luigi->flags.bits.absTarget = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, lead4))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_30(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                sprite_objects_draw_obj_tiles(0x4C, 0xC);
            }

            if (step_in_window(luigi, windowLo, stepEnd))
            {
                set_body_part(mario, 0xFF000001, 8, -0x28, 0);
                if ((gSys.keys[1].pressed & 1) != 0)
                {
                    body_set_pose(7, mario, 8, -0x28);
                    obj_free_parts(mario);
                    press_mark_a_done();
                    if (!press_others_open(1))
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
                    press_mark_a_done();
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    body_speed_reset(mario, luigi, target);
                    display_flush();
                    obj_free_parts(mario);
                }
                else if (luigi->progress <= stepEnd)
                {
                    if ((gSys.keys[1].pressed & 0xFF000001) != 0 || (gSys.keys[1].pressed & 3) != 0)
                    {
                        press_mark_a_done();
                        if (!press_others_open(0xFF000001))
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
        timingMode = TIMING_RESULT(luigi);

        if (timingMode != TIMING_PENDING && step_in_window(luigi, windowLo2, stepEnd) &&
            timingMode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, hero_a_start_anim_2032);
            return;
        }
    }

    if (step_reached(luigi, windowLo))
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0x10, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xC, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }
    if (step_reached(luigi, stepEnd))
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 1, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            obj_stop(target);
        play_sound(0x53, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* sprite_set_action() arg for a hero whose pose is set (normal images), and for one with no pose (-1). */

/* Pair-move state: steps both heroes until hero A has caught up with hero B (A's X at or past
   B's). Then both heroes still on the field take their jump actions, hero A's destination is
   set 0x30 units above the partner (its position plus its offsets), the low 12 bits of timer2
   (the effect-pending count) are set to 1 and hero_a_walk_toward_partner takes over. */
void hero_a_copy_partner_pos(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 highBits;
    u32 timer2;

    step_motion(mario);
    step_motion(luigi);
    if (mario->posX >= luigi->posX)
    {
        play_sound(0xAE, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xB, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xF, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        mario->targetX = target->posX + (target->ofsX << 8);
        mario->targetY = target->posY + (target->ofsY << 8);
        mario->targetZ = target->posZ + (target->ofsZ << 8) + 0x3000;
        timer2 = mario->timer2;
        highBits = 0xFFFFF000;
        highBits &= timer2;
        mario->timer2 = highBits | 1;
        self->state = hero_a_walk_toward_partner;
    }
}

/* Pair-move state: eases hero A toward the destination hero_a_copy_partner_pos set
   (9/10 of its position plus 1/10 of the destination, averaged with its last offset),
   lifts it one unit a frame and carries hero B along. When the offset from its target
   gets short it spawns effect 0x2FBA once; when it is under 9 both heroes take their
   landing actions and hero A drops onto the partner (hero_a_drop_and_land_with_b). */
void hero_a_walk_toward_partner(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 easedX;
    s32 easedY;
    s32 dist;

    easedX = (mario->posX * 0xE6 + mario->targetX * 0x1A) / 0x100;
    easedY = (mario->posY * 0xE6 + mario->targetY * 0x1A) / 0x100;

    mario->posX += (easedX - mario->baseX + mario->u.dx) / 2;
    mario->posY += (easedY - mario->baseY + mario->dy) / 2;
    mario->posZ += 0x100;
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    mario->u.dx = mario->posX - mario->baseX;
    mario->dy = mario->posY - mario->baseY;

    dist = SQRT(mario->u.dx * mario->u.dx + mario->dy * mario->dy);
    if (dist < 0x10 && (mario->timer2 & 0xFFF))
    {
        /* the low 12 bits are the "effect pending" count hero_a_copy_partner_pos set */
        u32 highBits = 0xFFFFF000;

        mario->timer2 &= highBits;
        effect_spawn_at(0x2FBA, mario->posX / 0x100, mario->posY / 0x100, mario->posZ / 0x100 - 14, mario);
    }
    if (dist < 9)
    {
        play_sound(0x8E, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0xA, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0xE, 0x2061, 0);
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        mario->dh = mario->posZ - mario->baseZ;
        mario->targetZ = target->posZ + (target->ofsZ << 8);
        mario->work.mash.landed = 1;
        self->state = hero_a_drop_and_land_with_b;
    }
}

/* Pair-move state after hero_a_walk_toward_partner: hero A (carrying hero B along) falls onto
   the partner. Its vertical speed is damped to 217/256 and pulled down by gravity (0x4CCC/256)
   each frame. While the button window (link) is open, pressing A or B gives hero B pose 0x16
   once. When A reaches the height set on the partner it lands: hero B, if on the field, gets a
   new rate (0x4000 / 11) and its progress reset, A's speed is halved and hero_a_fall_settle_211c
   takes over. */
void hero_a_drop_and_land_with_b(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work.mash.landed != 0 && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        body_set_pose(6, luigi, 0x16, 0);
        mario->work.mash.landed = 0;
    }
    mario->dh = (mario->dh * 217 - 0x4CCC) / 0x100;
    mario->posZ += mario->dh;
    luigi->posZ = mario->posZ;
    if (mario->targetZ >= mario->posZ)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            START_PATH(luigi, 11);
        }
        mario->work.mash.presses = 0;
        mario->work.mash.button = 1;
        mario->dh /= 2;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = hero_a_fall_settle_211c;
    }
}

/* Hero A's fall-and-settle step: A drops with its velocity damped, the partner's sprite scale
   follows B's height, and once B's progress reaches the end the frames are drawn and the
   fall either ends (timer phase 1) or switches to the key-toggle state. */
void hero_a_fall_settle_211c(struct Actor *self)
{
    struct ActorPart *marioPart;
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 end;
    s32 zero;
    s32 full;
    s32 vel;
    s32 newVel;
    s32 tmode;

    marioPart = gWorld->slots[SLOT_MARIO];
    mario = &marioPart->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    end = PATH_END;
    zero = 0;
    full = PATH_END;
    state_stack_advance_progress(luigi);
    vel = marioPart->body.dh;
    if (target->sprite->scaleY < 0xA0)
        newVel = vel / 2;
    else
        newVel = vel * 0xF3 / 0x100;
    mario->dh = newVel;
    mario->posZ += mario->dh;
    luigi->posZ = mario->posZ;
    target->sprite->scaleY = DIV(luigi->posZ - target->posZ, target->ofsZ);

    if (mario->work.mash.landed != 0)
    {
        if (luigi->progress < end)
            luigi->flags.bits.absTarget = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            if (step_reached(luigi, 0))
            {
                if (gWorld->brosFlags.bits.slowPress)
                    body_speed_60(mario, luigi, target);
                else
                    body_speed_100(mario, luigi, target);
                sprite_objects_draw_obj_tiles(0x4C, 0xC);
            }

            if (step_in_window(luigi, zero, full))
            {
                set_body_part(luigi, 3, 0, -0x10, 1);
                if ((gSys.keys[1].pressed & 3) != 0)
                    SET_TIMING_RESULT(luigi, TIMING_HIT);
            }

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                if (step_reached(luigi, end))
                {
                    gWorld->mode.bits.pressDone |= 3;
                    SET_TIMING_RESULT(luigi, TIMING_MISSED);
                    if (gWorld->brosFlags.bits.slowPress)
                        body_speed_100(mario, luigi, target);
                    else
                        body_speed_100(mario, luigi, target);
                    display_flush();
                    obj_free_parts(luigi);
                }
                else if (luigi->progress <= end && (gSys.keys[1].pressed & 3) != 0)
                {
                    gWorld->mode.bits.pressDone |= 3;
                    if ((gWorld->mode.bits.pressDone & ~3) == 0)
                    {
                        SET_TIMING_RESULT(luigi, TIMING_MISSED);
                        if (gWorld->brosFlags.bits.slowPress)
                            body_speed_100(mario, luigi, target);
                        else
                            body_speed_100(mario, luigi, target);
                        display_flush();
                        obj_free_parts(luigi);
                    }
                }
            }
        }
        tmode = TIMING_RESULT(luigi);

        if (tmode != TIMING_PENDING && step_in_window(luigi, full, end) && tmode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, hero_a_key_toggle_step);
            return;
        }
    }
    if (TIMING_RESULT(luigi) == TIMING_HIT && (gSys.keys[1].pressed & mario->work.mash.button) != 0)
    {
        mario->work.mash.presses++;
        mario->work.mash.button ^= 3;
    }
    if (luigi->flags.motion.done)
        self->state = hero_b_bind_partner_fx;
}

/* Pair-action state: waits for hero B's sprite animation to finish, then ends the bind on the partner:
 * resolves B's hit on the partner, spawns effect 0x70B on the partner if it is still showing or flagged, puts
 * both heroes that stand on the field (mode 2 or 4) into action 5, mirrors B and sends it 0x28 units right
 * and up, then hands over to hero_pair_scale_and_settle. */
void hero_b_bind_partner_fx(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 fxX;
    s32 fxY;
    s32 fxZ;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x63, -1);
        target->part->battleFlags.bits.staysUp = 0;
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(8) |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;

        /* Effect at the target's position (8.8 fixed point plus its sprite offset). */
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            fxX = target->baseX / 0x100 + target->ofsX;
            fxY = target->baseY / 0x100 + target->ofsY;
            fxZ = target->baseZ / 0x100 + target->ofsZ;
            effect_spawn_at(0x70B, fxX, fxY, fxZ, target);
        }

        /* Action 5 for each hero on the field: animation SPRITE_MARIO without a pose, else SPRITE_LUIGI. */
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_JUMP);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->sprite->oam.bits.flipX = 1;

        /* Hero B moves 0x28 units right of where it stands and 0x28 up. */
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX + 0x28,
                          luigi->baseY / 0x100 + luigi->ofsY, 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x28;
            set_motion_offsets(luigi, 0x600);
        }
        mario->targetX = mario->posX;
        self->state = hero_pair_scale_and_settle;
    }
}

/* Hero pair: grows the partner's sprite back to full scale (0x100), keeps hero A level with hero B
   beside it, and once hero B's step reaches its ratio, switches both heroes to their pose. When hero B
   is flagged (0x20) it sets the slot off, resets the sprite scale, spawns an effect on each hero and
   hands over to pair_end_place_both_b. */
void hero_pair_scale_and_settle(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    if (target->sprite->scaleY <= 0xFF)
    {
        target->sprite->scaleY += 8;
        if (target->sprite->scaleY > 0x100)
            target->sprite->scaleY = 0x100;
    }
    mario->posX = mario->targetX * 2 - luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    if (arc_mark_reached(luigi))
    {
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_FALL);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_FALL);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        target->sprite->scaleY = 0x100;
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_LAND);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_LAND);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = pair_end_place_both_b;
    }
}

/* Waits for hero B's animation to end, then sends hero B and then hero A back
   to their home targets, puts them in their idle pose facing along their span
   and hands each one over to the finish-rebuild state. */
void pair_end_place_both_b(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(&luigiPart->body))
        {
            HERO_WALK_HOME(luigi, 0x400);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_REST_POSE(luigi);
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_END_ACTION(luigi);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_WALK_HOME(mario, 0x400);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_REST_POSE(mario);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_END_ACTION(mario);
        }
    }
}

/* Pair-move state: counts the button presses made in alternation (A, then B, then A...: mash.button flips
 * between A_BUTTON and B_BUTTON) while hero A's animation plays. When the animation ends, hero A, if on the
 * field, gets a new rate (0x4000 / 0x50) and its progress reset, and hero_pair_attach_2dac takes over. */
void hero_a_key_toggle_step(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if ((gSys.keys[1].pressed & mario->work.mash.button) != 0)
    {
        mario->work.mash.presses++;
        mario->work.mash.button ^= A_BUTTON | B_BUTTON;
    }
    if (mario->sprite->flags.bits.animDone)
    {
        if (ACTOR_ACTIVE(mario))
        {
            mario->motionStart = DIV(PATH_END, 0x50);
            mario->progress = 0;
            mario->flags.bits.absTarget = 0;
        }
        self->state = hero_pair_attach_2dac;
    }
}

extern const u8 gAttachPhaseTable[];

/* Attach step of a hero pair: while A is pressed, body_a presses its way to the
   partner's drop, and when the press count is high enough the partner gives up
   an item (a reward for the slot machine), and the attach ends with the pair arriving. */
void hero_pair_attach_2dac(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct PartTemplate *drops;
    struct Actor *fxObj;
    s32 weightTotal;
    u32 itemId;
    u32 itemKind;
    u32 fxId;
    s32 fxX;
    s32 fxY;
    s32 fxZ;
    u8 phase[3];

    state_stack_advance_progress(mario);
    drops = target->part->template;
    weightTotal = drops->dropWeight1 + drops->dropWeight0;
    if (weightTotal != 0 && (gSys.keys[1].pressed & mario->work.mash.button) != 0)
    {
        mario->work.mash.presses++;
        mario->work.mash.button ^= A_BUTTON | B_BUTTON;
        memcpy(phase, gAttachPhaseTable, 3);
        if (!target->part->turns.half.hi.bits.dropState &&
            DIV(phase[gWorld->turnFlags.bits.brosLevel] * 8, weightTotal + 4) < mario->work.mash.presses)
        {
            mario->work.mash.button = 0;
            if (gWorld->brosFlags.bits.slowPress)
                body_speed_100(mario, luigi, target);
            else
                body_speed_100(mario, luigi, target);
            obj_free_parts(luigi);
            display_flush();
            body_set_pose(2, mario, 0x28, -0x18);
            /* roll the drop: dropWeight0 is the common item, dropWeight1 the rare one */
            if (drops->dropWeight0 <= (u32)rand_below(weightTotal, mt19937_next()))
                itemId = drops->dropItem1;
            else
                itemId = drops->dropItem0;
            apply_slot_reward(itemId, 1);
            target->part->turns.bits.dropState = 1;
            fxId = 0;
            itemKind = itemId >> 7;
            if (itemKind == 4)
            {
                fxId = gItemTable[itemId & 0x7F].icon + 0x4188;
                show_slot4_text_left(*gItemTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(0x67, -1);
            }
            else if (itemKind == 1)
            {
                fxId = 0x4193;
                show_slot4_text_left(*gRowTableC[itemId & 0x7F].names[gSys.lang]);
                play_sound(0x67, -1);
            }
            else if (itemKind == 2)
            {
                fxId = 0x4194;
                show_slot4_text_left(*gRowTable[itemId & 0x7F].names[gSys.lang]);
                play_sound(0x67, -1);
            }
            if (fxId != 0)
            {
                /* the item's effect object starts at the target's position */
                fxObj = obj_spawn_linked(mario, fxId, NULL);
                fxObj->posX = target->posX + (target->ofsX << 8);
                fxObj->posY = target->posY + (target->ofsY << 8);
                fxObj->posZ = target->posZ + (target->ofsZ << 8);
                fxObj->showFlags.bits.shadow = 1;
                if (ACTOR_ACTIVE(fxObj))
                    fxObj->state = body_set_target_offset;
            }
        }
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x55, -1);
        if (gWorld->brosFlags.bits.slowPress)
            body_speed_100(mario, luigi, target);
        else
            body_speed_100(mario, luigi, target);
        obj_free_parts(luigi);
        display_flush();
        target->part->battleFlags.bits.staysUp = 0;
        luigi->statusArg.bits.value = 0;
        luigi->statusExtra = 0x100;
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(8) |
                                   HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            fxX = target->baseX / 0x100 + target->ofsX;
            fxY = target->baseY / 0x100 + target->ofsY;
            fxZ = target->baseZ / 0x100 + target->ofsZ;
            effect_spawn_at(0x2E47, fxX, fxY, fxZ, target);
        }
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_JUMP);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_JUMP);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        luigi->sprite->oam.bits.flipX = 1;
        if (ACTOR_ACTIVE(luigi))
        {
            place_targets(luigi, luigi->baseX / 0x100 + luigi->ofsX + 0x28,
                          luigi->baseY / 0x100 + luigi->ofsY, 0, -1);
            luigi->arcHeight = luigi->baseZ / 0x100 + 0x28;
            set_motion_offsets(luigi, 0x600);
        }
        mario->targetX = mario->posX;
        self->state = hero_pair_arrive;
    }
}

/* Pair step while hero A is brought in beside hero B: moves B, scales the partner's sprite back to full size,
 * mirrors A across B, and once B's approach ratio is reached switches both heroes to their landing action.
 * When B gets the arrival flag (0x20), spawns the landing effects on both and hands over to hero_pair_finish. */
void hero_pair_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    if (target->sprite->scaleY <= 0xFF)
    {
        target->sprite->scaleY += 8;
        if (target->sprite->scaleY > 0x100)
            target->sprite->scaleY = 0x100;
    }
    mario->posX = mario->targetX * 2 - luigi->posX;
    mario->posY = luigi->posY;
    mario->posZ = luigi->posZ;
    if (arc_mark_reached(luigi))
    {
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_FALL);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_FALL);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        target->sprite->scaleY = 0x100;
        effect_spawn_at(0x1E, POS_PX(luigi), luigi);
        effect_spawn_at(0x1E, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            HERO_SET_ACTION(mario, HERO_LAND);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            HERO_SET_ACTION(luigi, HERO_LAND);
            luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_pair_finish;
    }
}

/*
 * Once hero B's animation has finished (sound 0x53), sends hero B and then hero A back to
 * their home positions (data->target, in pixels) at speed 0x400, each in its standing pose
 * (SPRITE_MARIO_REST, or SPRITE_LUIGI_REST when it has a pose) facing the way its span says, and leaves both
 * waiting in enter_finish_rebuild for the walk to end.
 */
void hero_pair_finish(struct Actor *self)
{
    struct Actor *mario;
    struct ActorPart *luigiPart;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI];
    luigi = &luigiPart->body;
    if (luigi->sprite->flags.bits.animDone)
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

/* For an active body (ACTOR_ACTIVE), sets its targets to its whole-pixel target position plus its sprite
 * offset (the x target 30 px further left), sets its height to the target z plus 40 px and starts its motion
 * offsets at speed 0x600. Then the body moves on to body_step_reset_pose. */
void body_set_target_offset(struct Actor *self)
{
    s32 roundX;
    s32 roundY;
    s32 roundZ;
    s32 spotX;

    if (ACTOR_ACTIVE(self))
    {
        roundX = self->baseX;
        if (roundX < 0)
        {
            roundX += 0xff;
        }
        spotX = (roundX >> 8) + self->ofsX - 0x1e;
        roundY = self->baseY;
        if (roundY < 0)
        {
            roundY += 0xff;
        }
        place_targets(self, spotX, (roundY >> 8) + self->ofsY, 0, -1);
        roundZ = self->baseZ;
        if (roundZ < 0)
        {
            roundZ += 0xff;
        }
        self->arcHeight = (roundZ >> 8) + 0x28;
        set_motion_offsets(self, 0x600);
    }
    self->state = body_step_reset_pose;
}

/* Steps the body's motion each frame. Once its motion has reached the target, releases the sprite from the
 * active list and moves on to hero_pair_end_when_idle. */
void body_step_reset_pose(struct Actor *self)
{
    step_motion(self);
    if (self->flags.motion.done)
    {
        obj_detach_active(self->sprite);
        self->state = hero_pair_end_when_idle;
    }
}

/* Starts hero A's 0x2032 animation: sets two top bits of the world mode, then, if hero A's body is
   drawn, starts its action 8 and sets its sprite mode. The body then moves to
   hero_a_anim_2032_sprite, which waits for the animation to finish. */
void hero_a_start_anim_2032(struct Actor *self)
{
    struct Actor *mario;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (ACTOR_ACTIVE(mario))
    {
        sprite_set_action(mario, 8, 0x2032, 0);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    self->state = hero_a_anim_2032_sprite;
}

/* Sets the body's state to hero_pair_place_b_beside_a, which places hero B beside hero A. */
void hero_b_steps(struct Actor *self)
{
    self->state = hero_pair_place_b_beside_a;
}

/* Sets the body's state to hero_b_take_target_pose, which has hero B take its target pose. */
void hero_b_set_take_target_state(struct Actor *self)
{
    self->state = hero_b_take_target_pose;
}

/* Sets up hero B's fall: its timer and fall speed (dh) both get 0x400, then the body goes on to
 * hero_b_fall_and_land. */
void hero_b_set_fall_timers(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    luigi->u.dx = 0x400;
    luigi->dh = 0x400;
    self->state = hero_b_fall_and_land;
}

/*
 * Hero A's step while hero B walks in beside its partner. Moves hero B; once its flag 0x20 is
 * set (it has arrived), spawns the landing effect, plays sound 0x30, shifts hero B 0x120 px
 * right of its spot, lands it at the partner's height, and hands hero A to hero_b_place_beside_partner.
 */
void hero_b_enter_side(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    step_motion(luigi);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2FF9, POS_PX(luigi), luigi);
        play_sound(0x30, -1);
        luigi->posX += 0x12000;
        luigi->baseX = luigi->posX;
        luigi->baseY = luigi->posY = target->posY;
        self->state = hero_b_place_beside_partner;
    }
}

/* Runs while the body waits on hero A: steps hero A's motion, and once its flag 0x20 is set, stops
   its animation if it is in mode 2 or 4 (back to the idle frame, no mirror) and moves on to
   hero_a_step_16_b_idle. */
void hero_a_stop_anim(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(mario);
    if (mario->flags.motion.done)
    {
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 0, -1, 0);
            mario->sprite->oam.bits.flipX = 0;
            mario->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = hero_a_step_16_b_idle;
    }
}

/* Waits as the pair's last state. Once neither hero has a state left (both are idle), it frees the
 * slot-4 tiles and releases this body. */
void hero_pair_end_when_idle(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL && luigi->state == NULL)
    {
        release_slot4_tiles();
        obj_release(self);
    }
}

/*
 * State while hero B steps and hero A plays the 0x2032 animation. Once hero A's sprite flag
 * bit 3 is set, the slot value 0x53 is cleared, hero A switches to action 9 with sprite mode 1
 * if its mode field (bits 1-2) is 1 or 2, and the state moves on to hero_a_copy_partner_pos.
 */
void hero_a_anim_2032_sprite(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    step_motion(&gWorld->slots[SLOT_LUIGI]->body);
    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        if (ACTOR_ACTIVE(mario))
        {
            sprite_set_action(mario, 9, 0x2032, 0);
            mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
        self->state = hero_a_copy_partner_pos;
    }
}
