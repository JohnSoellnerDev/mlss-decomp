/* Thunder Bros. (gLuigiBrosAttacks[6]): Luigi charges himself (B), jumps off Mario's head at the target (B) and
 * strikes; with a press at the right time he rises above the enemies and strikes them all. When the charge
 * fails, both get the shock. A during the jump starts the advanced form (object_states.c). Luigi's child is the
 * spark, later the glow around him. */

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

/* Starts a bros move with thunder_bros_line_up. */
u32 thunder_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, thunder_bros_line_up);
    return 1;
}

void thunder_bros_line_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    gWorld->brosMove = BROS_THUNDER;
    gWorld->mode.bits.advance = (gParty->bros[1].hintHand & 1) + (gParty->bros[1].advancedHand & 1) * 2;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, battle_map_camera_x(focus_obj()) + 0x40, battle_map_camera_y(focus_obj()) + 0x6E,
                     0, -1);
        path_set_speed(mario, 0x200);
    }
    HERO_REST_AND_END(mario);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(focus_obj()) + 0x1E, battle_map_camera_y(focus_obj()) + 0x6E,
                     0, -1);
        path_set_speed(luigi, 0x200);
    }
    HERO_REST(luigi);
    self->state = thunder_bros_luigi_back;
}

void thunder_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == NULL)
    {
        HERO_START_PATH(luigi, 0x10);
        self->state = thunder_bros_spark;
    }
}

void thunder_bros_spark(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *spawned;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x87, -1);
        HERO_PLAY_ONCE(luigi, 0, 0x2055);
        spawned = actor_spawn_child(luigi, 0x208B, NULL);
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth - 3;
        spawned->flags.bits.noShadow = 1;
        spawned->posX += 0x1200;
        spawned->posZ += 0xE00;
        spawned = actor_spawn_child(spawned, 0, NULL);
        sprite_set_action(spawned, 0, 0x20B9, 0);
        spawned->posZ += 0x1000;
        spawned->sprite->flags.bits.mode = ANIM_LOOP;
        spawned->flags.bits.ownDepth = 1;
        spawned->sprite->depth = luigi->sprite->depth + 2;
        spawned->flags.bits.noShadow = 1;

        HERO_START_PATH(luigi, 0x78);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_bros_charge;
    }
}

void thunder_bros_charge(struct Actor *self)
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
    path_advance_flagged(luigi);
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
        PRESS_SLOW_DOWN(luigi, leadStep, 50, mario, luigi, target);

        PRESS_WINDOW(luigi, stepMark, stepEnd, luigi, B_BUTTON, 0, -0x28, 3, 0, -0x3C, mario, luigi, target);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_MISSED(luigi, stepEnd, luigi, B_BUTTON, 0, -0x3C, mario, luigi, target);
        }
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, windowLo, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, thunder_bros_glow);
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

    actor_release(luigi->child->child);
    actor_release(luigi->child);
    play_sound(0x9B, -1);
    HERO_PLAY_ONCE(luigi, 3, 0x2055);
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, AIM_X(mario) - 0x14, AIM_Y(mario), 0, -1);
        path_set_speed(luigi, 0x200);
    }
    self->state = thunder_bros_missed_touch;
}

/* Luigi has shocked himself and staggers into Mario, then both into the target. */
void thunder_bros_missed_touch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_PLAY_LOOP(mario, 0, 0x2037);
        HERO_PLAY_LOOP(luigi, 4, 0x2055);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 10, AIM_Y(target), 0, -1);
            path_set_speed(luigi, 0x200);
        }
        self->state = thunder_bros_missed_hit;
    }
}

void thunder_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
    mario->posX += luigi->posX - luigi->baseX;
    mario->posY += luigi->posY - luigi->baseY;
    mario->posZ += luigi->posZ - luigi->baseZ;
    if (luigi->flags.motion.done)
    {
        play_sound(0x63, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(0) | HIT_THUNDER | HIT_PIERCES |
                       HIT_POPUP_ON_GROUND);
        SPAWN_HIT_EFFECT_AT(0x6C4, target, 0, 0);
        HERO_START_PATH(luigi, 0x10);
        self->state = thunder_bros_missed_return;
    }
}

void thunder_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);

        HERO_RETURN_HOME(mario, 0x400);

        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void thunder_bros_glow(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    actor_release(luigi->child->child);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    HERO_PLAY_ONCE(luigi, 1, 0x2066);
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 1, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    self->state = thunder_bros_jump_on_mario;
}

void thunder_bros_jump_on_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 height;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        HERO_PLAY_ONCE(luigi, 2, 0x2066);
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 2, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_PX(mario) - 12, -1);
            if (mario == &mario->part->body)
                height = mario->ofsZ;
            else
            {
                actor_load_touch_box(mario, 0);
                height = mario->boxMaxZ;
            }
            height += mario->baseZ / 0x100;
            height = height + DIV(0x400, (height * height) / 64 + 0x20);
            luigi->arcHeight = height;
            path_set_jump_speed(luigi, 0x400);
        }
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = thunder_bros_mario_fall;
    }
}

/* Until Luigi comes down on Mario, A starts the advanced form. */
void thunder_bros_mario_fall(struct Actor *self)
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
    path_step(luigi);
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
                bros_dim_background(0x4C, 0xC);
            }

            if (step_in_window(luigi, leadPart, end))
            {
                if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
                    hero_show_button(mario, 1, -22, 0, 0);
                else if (gWorld->mode.bits.advance == ADVANCE_HINT)
                    hero_show_button(mario, 0xFF000000, -22, 0, 0);
                if ((gSys.keys[1].pressed & A_BUTTON) != 0)
                {
                    battle_word_show(7, mario, 8, -0x28);
                    hero_hide_button(mario);
                    press_mark_a_done();
                    if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                    {
                        body_speed_reset(mario, luigi, target);
                        bros_undim_background();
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
                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (luigi->progress <= end)
                {
                    if ((gSys.keys[1].pressed & A_BUTTON) != 0 ||
                        (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)) != 0)
                    {
                        press_mark_a_done();
                        if ((gWorld->mode.bits.pressOpen & ~1) == 0)
                        {
                            SET_TIMING_RESULT(luigi, TIMING_MISSED);
                            body_speed_reset(mario, luigi, target);
                            bros_undim_background();
                            hero_hide_button(mario);
                            battle_word_show(6, mario, 8, -0x28);
                        }
                    }
                }
            }
        }
        timerMode = TIMING_RESULT(luigi);
        if (timerMode != TIMING_PENDING && step_in_window(luigi, lead, end) && timerMode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, thunder_adv_start);
            return;
        }

        if (!step_reached(luigi, end))
            return;
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = thunder_bros_mario_bounce;
}

void thunder_bros_mario_bounce(struct Actor *self)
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
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepEnd = PATH_END;
    path_step(luigi);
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
        enter_state(self, thunder_bros_high_jump);
        return;
    }

    if (luigi->posZ < luigi->baseZ && luigi->posZ < mario->posZ + (mario->ofsZ << 8))
    {
        if (mario->sprite->scaleY == 0x100)
        {
            HERO_PLAY_ONCE(luigi, 3, 0x2066);
            if (luigi->child != NULL)
            {
                sprite_set_action(luigi->child, 3, 0x2095, 0);
                luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
            }
            HERO_PLAY_LOOP(mario, 0, 0x2037);
        }
        mario->sprite->scaleY = DIV(luigi->posZ, mario->posZ / 0x100 + mario->ofsZ);
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x2B, -1);
        HERO_PLAY_ONCE(luigi, 4, 0x2066);
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 4, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(target) - 0x10, AIM_Y(target), AIM_Z(target), -1);
            JUMP_ON_TOP(luigi, target, 0x400, 0x20, 0x500);
        }
        self->state = thunder_bros_weak_hit;
    }
}

void thunder_bros_weak_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_step(luigi);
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
            HERO_STAND(mario);
        }
    }
    if (luigi->flags.motion.done)
    {
        actor_release(luigi->child);
        play_sound(0x55, -1);
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(1) | HIT_THUNDER | HIT_PIERCES |
                       HIT_REACHES | HIT_LOWERS_DEF | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x6C4, target, 0, 0);
        HERO_PLAY_ONCE(luigi, 5, 0x2066);
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 5, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        self->state = thunder_bros_weak_hop;
    }
}

void thunder_bros_weak_hop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x2B, -1);
        HERO_PLAY_ONCE(luigi, 6, 0x2066);
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 6, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x18, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 0xC, 0x400);
        }
        luigi->motionStart = 0x2E8; /* 0x4000 / 22 */
        self->state = thunder_bros_weak_return;
    }
}

void thunder_bros_weak_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(mario, 0x400);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void thunder_bros_high_jump(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    effect_spawn_at(0x2F7D, POS_PX(self), self);
    HERO_PLAY_ONCE(luigi, 4, 0x2066);
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 4, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    luigi->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(tracked_obj()) + 0xA0,
                     battle_map_camera_y(tracked_obj()) + 0x73, 0x55, -1);
        SET_JUMP_ARC(luigi, 0x5C, 0x433);
    }
    SET_TIMING_RESULT(luigi, TIMING_PENDING);
    self->state = thunder_bros_high_rise;
}

void thunder_bros_high_rise(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 rate;
    s32 leadFar;
    s32 nearEdge;
    s32 leadNear;
    s32 end;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        if (mario->sprite->scaleY > 0xFF)
        {
            mario->sprite->scaleY = 0x100;
            HERO_STAND(mario);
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
        enter_state(self, thunder_bros_strike);
        return;
    }

    if (step_reached(luigi, nearEdge))
    {
        HERO_PLAY_LOOP(luigi, 7, 0x2066);
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 7, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x11F, -1);
        HERO_PLAY_ONCE(luigi, 10, 0x2066);
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 10, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi), AIM_Y(luigi), 0, -1);
            path_set_accel(luigi, 0, 0x100);
        }
        self->state = thunder_bros_fizzled_hit;
    }
}

/* Too late: Luigi falls to the ground, which still hits all enemies, only weaker. */
void thunder_bros_fizzled_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 i;

    path_accel_step(luigi);
    luigi->child->posX = luigi->posX;
    luigi->child->posY = luigi->posY;
    luigi->child->posZ = luigi->posZ;
    if (luigi->flags.motion.done)
    {
        play_sound(0x9B, -1);
        actor_release(luigi->child);
        HERO_PLAY_LOOP(luigi, 0xB, 0x2066);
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
                SET_HIT_STATUS(luigi, 0x1E, 0xCC);
                resolve_contact_action(luigi, targetBody, 0, 0,
                                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(2) | HIT_THUNDER |
                                           HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                SPAWN_HIT_EFFECT_AT(0x6D4, targetBody, 0, 0);
            }
        }
        HERO_START_PATH(luigi, 0x20);
        self->state = thunder_bros_fizzled_return;
    }
}

void thunder_bros_fizzled_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(mario, 0x400);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void thunder_bros_strike(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(0x15E, -1); /* plays sound 0x15E */
    HERO_PLAY_ONCE(luigi, 8, 0x2066);
    if (luigi->child != NULL)
    {
        sprite_set_action(luigi->child, 8, 0x2095, 0);
        luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
    }
    actor_release(luigi->child);
    effect_spawn_at(0x69F, POS_PX(luigi), luigi);
    self->state = thunder_bros_strike_wait;
}

void thunder_bros_strike_wait(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        HERO_START_PATH(luigi, 0xE);
        self->state = thunder_bros_strike_all;
    }
}

void thunder_bros_strike_all(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target;
    s32 i;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        for (i = 0; i < 6; i++)
        {
            target = &gWorld->slots[i]->body;
            if (target->mode.bits.side == SIDE_ENEMY && !target->part->attackFlags.bits.untargetable)
            {
                SET_HIT_STATUS(luigi, 0x55, 0xC0);
                resolve_contact_action(luigi, target, 0, 0,
                                       HIT_LUIGI | HIT_HAND | HIT_BROS_ATTACK | HIT_STEP(3) | HIT_THUNDER |
                                           HIT_PIERCES | HIT_LOWERS_DEF | HIT_POPUP_ON_GROUND);
                luigi->count++;
                SPAWN_HIT_EFFECT_AT(0, target, 0, 0);
            }
        }
        HERO_PLAY_LOOP(luigi, 9, 0x2066);
        if (luigi->child != NULL)
        {
            sprite_set_action(luigi->child, 9, 0x2095, 0);
            luigi->child->sprite->flags.bits.mode = ANIM_LOOP;
        }
        HERO_START_PATH(luigi, 0x20);
        self->state = thunder_bros_strike_fall;
    }
}

void thunder_bros_strike_fall(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        HERO_ACT_ONCE(luigi, HERO_JUMP);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x28, AIM_Y(luigi), 0, -1);
            SET_JUMP_ARC(luigi, luigi->baseZ / 0x100 + 2, 0x600);
        }
        self->state = thunder_bros_strike_return;
    }
}

void thunder_bros_strike_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        play_sound(0x53, -1);
        HERO_RETURN_HOME(mario, 0x400);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}
