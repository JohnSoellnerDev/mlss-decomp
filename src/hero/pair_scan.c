/* Cyclone Bros. (gLuigiBrosAttacks[4]): Luigi hammers Mario flat (B) and jumps on him; mashing A during the
 * jump winds Mario up. Then the two spin from enemy to enemy, each hit costing one turn of the winding, and the
 * D-pad picks the next enemy. The advanced form ends with a last blow (B, then A). The attack starts in
 * jitter_place.c; the start of Fire Bros. (pair_child.c) follows. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_scan.h"
#include "system/agb_main.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "hero/pair_child.h"
#include "hero/hero_inline.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"
#include "hero/timed_press.h"
#include "hero/pair_start.h"
#include "actor/actor_inline.h"

void cyclone_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        HERO_START_PATH(luigi, 0x10);
        self->state = cyclone_bros_get_ready;
    }
}

void cyclone_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(luigi, 1, 0x2063);
        HERO_STAND(mario);
        self->state = cyclone_bros_raise_hammer;
    }
}

void cyclone_bros_raise_hammer(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x88, -1);
        HERO_PLAY_LOOP(luigi, 0xA, 0x2063);
        HERO_START_PATH(luigi, 20);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = cyclone_bros_hammer_mario;
    }
}

void cyclone_bros_hammer_mario(struct Actor *self)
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
    path_advance_flagged(luigi);

    if (luigi->progress < stepEnd)
    {
        luigi->flags.bits.absTarget = 0;
    }

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, stepStart, 40, mario, luigi, target);
        PRESS_WINDOW(luigi, stepStart, stepEnd, luigi, B_BUTTON, 0, 0x14, 3, 0, -0x28, mario, luigi, target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepEnd, luigi, B_BUTTON, 0, -0x28, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepStart, stepEnd) && timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, cyclone_bros_strike);
        return;
    }

    if (!luigi->flags.motion.done)
        return;

    HERO_PLAY_ONCE(luigi, 6, 0x2063);
    HERO_START_PATH(luigi, 7);
    self->state = cyclone_bros_missed_start;
}

/* Luigi knocks Mario over, then sideways into the target. */
void cyclone_bros_missed_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7E, -1);
        HERO_PLAY_ONCE(mario, 9, 0x2034);
        effect_spawn_at(0, POS_PX(mario), mario);
        self->state = cyclone_bros_missed_swing;
    }
}

void cyclone_bros_missed_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0xAF, -1);
        HERO_PLAY_ONCE(luigi, 7, 0x2063);
        HERO_START_PATH(luigi, 35);
        self->state = cyclone_bros_missed_push;
    }
}

void cyclone_bros_missed_push(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x7E, -1);
        effect_spawn_at(0, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 0xA, AIM_Y(target), target->baseZ / 0x100, -1);
            path_set_speed(mario, 0x400);
        }
        HERO_PLAY_LOOP(mario, 0xA, 0x2034);
        self->state = cyclone_bros_missed_hit;
    }
}

void cyclone_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x63, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(0) | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0, target, 0, 0);
        HERO_PLAY_ONCE(mario, 0xB, 0x2034);
        self->state = cyclone_bros_missed_recoil;
    }
}

void cyclone_bros_missed_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        if (mario->baseZ == 0)
        {
            if (ACTOR_ACTIVE(mario))
            {
                mario->state = cyclone_bros_missed_return;
            }
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                path_set_end(mario, AIM_X(mario) - 0x3A, AIM_Y(mario), 0, -1);
                SET_JUMP_ARC(mario, mario->baseZ / 0x100 + 8, 0x500);
            }
            SET_TIMING_RESULT(mario, TIMING_PENDING);
            self->state = cyclone_bros_missed_fall;
        }
    }
}

void cyclone_bros_missed_fall(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (arc_mark_reached(mario) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_PLAY_ONCE(mario, HERO_LAND, SPRITE_MARIO);
        effect_spawn_at(0x33, POS_PX(mario), mario);
        self->state = cyclone_bros_missed_land;
    }
}

void cyclone_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

void cyclone_bros_strike(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(luigi, 2, 0x2063);
    HERO_START_PATH(luigi, 2);
    self->state = cyclone_bros_strike_wait;
}

void cyclone_bros_strike_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        effect_spawn_at(0x2FE6, POS_PX(mario), mario);
        play_sound(0x7C, -1);
        HERO_START_PATH(mario, 24);
        self->state = cyclone_bros_flatten;
    }
}

void cyclone_bros_flatten(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    /* 0x100 is normal size */
    mario->sprite->scaleY = 0x110 - mario->progress / 0x40;
    if (mario->flags.motion.done)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), 6, -1);
            SET_JUMP_ARC(luigi, 0x3C, 0x399);
        }
        HERO_PLAY_LOOP(luigi, 6, 0x2053);
        mario->sprite->scaleY = 0x100;
        HERO_PLAY_LOOP(mario, 0, 0x2035);
        effect_spawn_at(0x2FF9, POS_PX(mario), mario);
        mario->work.press.hits = 0;
        mario->work.press.stage = 1;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = cyclone_bros_wind_up;
    }
}

/* The turns that are left when the winding up reaches its second and its third picture */
#define TURNS_FAST(most) DIV(most, 3)
#define TURNS_FASTEST(most) DIV((most) * 2 + 2, 3)

/* Luigi's jump onto the flat Mario. Each press of A counts, but the turns it winds up get ever more expensive
 * and end at 3, 6 or 9 by the level of the attack. */
void cyclone_bros_wind_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepStart;
    s32 stepEnd;
    s32 timerMode;
    s32 limit;
    s32 firstMark;
    s32 secondMark;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepStart = 0;
    stepEnd = PATH_END;
    path_step(luigi);

    if (luigi->posZ < luigi->baseZ && luigi->posZ / 0x100 < 0x10)
        mario->sprite->scaleY = DIV(luigi->posZ, 0x10);

    if (luigi->progress < stepEnd)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, 0, 40, mario, luigi, target);

        PRESS_FIRST(luigi, stepStart, stepEnd, mario, A_BUTTON, 0x16, 0);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(luigi, stepEnd, mario, A_BUTTON, mario, luigi, target);
        }
    }
    timerMode = TIMING_RESULT(luigi);

    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepStart, stepEnd) && timerMode == TIMING_HIT)
    {
        mario->work.press.hits++;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        if (gWorld->turnFlags.bits.brosLevel == 0)
        {
            limit = 3 - DIV(0x3C, mario->work.press.hits + 0x14);
            if (limit > 3)
                limit = 3;
            firstMark = TURNS_FAST(3);
            secondMark = TURNS_FASTEST(3);
        }
        else if (gWorld->turnFlags.bits.brosLevel == 1)
        {
            limit = 10 - DIV(200, mario->work.press.hits + 0x14);
            if (limit > 6)
                limit = 6;
            firstMark = TURNS_FAST(6);
            secondMark = TURNS_FASTEST(6);
        }
        else
        {
            limit = 13 - DIV(0x104, mario->work.press.hits + 0x14);
            if (limit > 9)
                limit = 9;
            firstMark = TURNS_FAST(9);
            secondMark = TURNS_FASTEST(9);
        }
        if (mario->work.press.stage < limit + 1)
        {
            mario->work.press.stage++;
            battle_word_show(1, mario, 0x16, -0x18);
            if (mario->work.press.stage == firstMark + 1)
            {
                effect_spawn_at(0x2FF9, POS_PX(mario), mario);
                HERO_PLAY_LOOP(mario, 1, 0x2035);
            }
            if (mario->work.press.stage == secondMark + 1)
            {
                effect_spawn_at(0x2FF9, POS_PX(mario), mario);
                HERO_PLAY_LOOP(mario, 2, 0x2035);
            }
        }
    }

    if (luigi->flags.motion.done)
    {
        body_speed_reset(mario, luigi, target);
        bros_undim_background();
        hero_hide_button(mario);
        luigi->posZ = mario->posZ - ((0x100 - mario->sprite->scaleY) << 4);
        sprite_set_action(luigi, mario->sprite->anim, 0x2064, mario->sprite->frame);
        luigi->sprite->flags.bits.mode = ANIM_LOOP;
        self->state = cyclone_bros_unroll;
    }
}

void cyclone_bros_unroll(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->scaleY <= 0xFF)
    {
        mario->sprite->scaleY += 0x10;
        luigi->posZ += 0x100; /* 1 pixel */
        if (mario->sprite->scaleY > 0x100)
        {
            mario->sprite->scaleY = 0x100;
            luigi->posZ = 0;
        }
    }
    else
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target), AIM_Y(target), 0, -1);
            path_set_accel(mario, 0, 0x33);
        }
        play_sound(0x8C, -1);
        self->state = cyclone_bros_spin;
    }
}

/* The flight to the target and the hit. As long as another enemy stands, or turns are left, the target stays up
 * even without HP. */
void cyclone_bros_spin(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    struct Actor *other;
    s32 first;
    s32 last;
    s32 i;

    path_accel_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    if (!mario->flags.motion.done)
    {
        mario->u.dx = mario->baseX - mario->posX;
        mario->dy = mario->baseY - mario->posY;
    }
    if (!mario->flags.motion.done)
        return;

    effect_spawn_at(0x2FF9, POS_PX(mario), mario);
    mario->work.press.stage--;
    if (gWorld->turnFlags.bits.brosLevel == 0)
    {
        first = TURNS_FAST(3);
        last = TURNS_FASTEST(3);
    }
    else if (gWorld->turnFlags.bits.brosLevel == 1)
    {
        first = TURNS_FAST(10);
        last = TURNS_FASTEST(10);
    }
    else
    {
        first = TURNS_FAST(13);
        last = TURNS_FASTEST(13);
    }
    if (mario->work.press.stage == last)
    {
        HERO_PLAY_LOOP(mario, 1, 0x2035);
        sprite_set_action(luigi, mario->sprite->anim, 0, 0);
    }
    if (mario->work.press.stage == first)
    {
        HERO_PLAY_LOOP(mario, 0, 0x2035);
        sprite_set_action(luigi, mario->sprite->anim, 0, 0);
    }
    play_sound(0x55, -1);
    i = 0;
    while (1)
    {
        other = &gWorld->slots[i]->body;
        if (other != target && other->mode.bits.side == SIDE_ENEMY &&
            !other->part->attackFlags.bits.untargetable)
            break;
        if (++i >= 6)
        {
            target->part->battleFlags.bits.staysUp = 1;
            break;
        }
    }
    if (mario->work.press.stage <= 0)
        target->part->battleFlags.bits.staysUp = 1;
    battle_word_show(2, luigi, 0, -0x30);
    HIT_TARGET(mario, target,
               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(1) | HIT_PIERCES |
                   HIT_REACHES | HIT_POPUP_ON_BODY);
    if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
    {
        switch (self->sprite->anim)
        {
        case 0:
            SPAWN_EFFECT_AT(0x2E65, target, 0, 0);
            break;
        case 1:
            SPAWN_EFFECT_AT(0x2E7A, target, 0, 0);
            break;
        case 2:
            SPAWN_EFFECT_AT(0x2E93, target, 0, 0);
            break;
        default:
            SPAWN_EFFECT_AT(0, target, 0, 0);
            break;
        }
        if (target->part->battleFlags.bits.staysUp && target->part->hp <= 0)
            mario->work.press.stage = 0;
    }
    if (mario->work.press.stage <= 0)
    {
        mario->work.press.stage = 0;
        mario->u.dx = -SQRT((mario->u.dx / 64) * mario->u.dx + mario->dy * (mario->dy / 64)) * 8;
        mario->dy = 0;
        HERO_PLAY_LOOP(mario, 9, 0x2035);
        HERO_PLAY_LOOP(luigi, 9, 0x2064);
        if (ACTOR_ACTIVE(self))
            self->state = cyclone_bros_slow_down;
    }
    else
    {
        mario->work.press.hits = 40;
        mario->work.vars[1] = cyclone_bros_target_keys(luigi);
        if (mario->work.vars[1] != 0)
            bros_dim_background(0x4C, 0xC);
        self->state = cyclone_bros_pick_next;
    }
}

/* They drift back from the hit, slower and slower, while the D-pad picks the next target. */
void cyclone_bros_pick_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work.vars[1] != 0)
    {
        hero_show_button(luigi, mario->work.vars[1], 0, -0x30, 0);
    }
    mario->u.dx = mario->u.dx * 0xE6 / 0x100;
    mario->dy = mario->dy * 0xE6 / 0x100;
    mario->posX += mario->u.dx;
    luigi->posX = mario->posX;
    mario->posY += mario->dy;
    luigi->posY = mario->posY;
    if (mario->work.vars[1] != 0)
    {
        cyclone_bros_pick_target(luigi);
        if ((gSys.keys[1].held & 0xF3) != 0) /* A, B or the D-pad */
        {
            mario->work.vars[1] = 0;
            if (mario->target != luigi->target)
            {
                mario->target = luigi->target;
            }
            hero_hide_button(luigi);
            bros_undim_background();
        }
    }
    if (mario->work.vars[0] > 0)
    {
        mario->work.vars[0]--;
    }
    else
    {
        hero_hide_button(luigi);
        bros_undim_background();
        if (ACTOR_ACTIVE(self))
        {
            self->state = cyclone_bros_unroll;
        }
    }
}

void cyclone_bros_slow_down(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 stopX = mario->baseX + 0x3C00;
    s32 pull = (target->baseX - stopX) * 25 / 0x100;

    mario->u.dx = mario->u.dx * 0xE6 / 0x100;
    if (pull < mario->u.dx)
    {
        mario->u.dx = (mario->u.dx + pull) / 2;
    }
    mario->posX += mario->u.dx;
    luigi->posX = mario->posX;
    if (mario->u.dx >= -256)
    {
        HERO_PLAY_LOOP(mario, 4, 0x2035);
        HERO_PLAY_LOOP(luigi, 8, 0x2053);
        HERO_START_PATH(luigi, 14);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = cyclone_bros_dizzy;
    }
}

/* Both are dizzy; in the advanced form B starts the last blow. */
void cyclone_bros_dizzy(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 windowStart;
    s32 windowEnd;
    s32 tmode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    windowStart = 0;
    windowEnd = PATH_END;
    path_advance_flagged(luigi);

    if (gWorld->mode.bits.advance != ADVANCE_NONE)
    {
        if (luigi->progress < windowEnd)
            luigi->flags.bits.absTarget = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(luigi, windowStart, 20, mario, luigi, target);

            PRESS_WINDOW_SHOWN(luigi, windowStart, windowEnd, luigi, PRESS_KEY_B_OR_BOTH, B_BUTTON, -0x18,
                               -0x30, 7, -0x2B, -0x28, mario, luigi, target);

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                PRESS_MISSED(luigi, windowEnd, luigi, PRESS_KEY_B_OR_BOTH, -0x2B, -0x28, mario, luigi,
                             target);
            }
        }
        tmode = TIMING_RESULT(luigi);
        if (tmode != TIMING_PENDING && step_in_window(luigi, windowStart, windowEnd) && tmode > TIMING_MISSED)
        {
            SET_TIMING_RESULT(luigi, TIMING_PENDING);
            enter_state(self, cyclone_adv_start);
            return;
        }
    }

    if (luigi->flags.motion.done)
    {
        target->part->battleFlags.bits.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);
        HERO_START_PATH(mario, 10);
        if (ACTOR_ACTIVE(mario))
            mario->state = cyclone_bros_mario_drop;
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 0x32, AIM_Y(luigi) + 0x14, 0, -1);
            SET_JUMP_ARC(luigi, 0x28, 0x500);
        }
        HERO_ACT_ONCE(luigi, HERO_FALL);
        self->state = cyclone_bros_luigi_fall;
    }
}

void cyclone_bros_luigi_fall(struct Actor *self)
{
    struct Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);
    if (arc_mark_passed(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    if (luigi->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_ACT_ONCE(luigi, HERO_LAND);
        effect_spawn_at(0x33, POS_PX(luigi), luigi);
        self->state = cyclone_bros_luigi_return;
    }
}

void cyclone_bros_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(luigi, 0x400);
    }
}

void cyclone_bros_mario_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2B, -1);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 30, AIM_Y(mario) - 10, 0, -1);
            SET_JUMP_ARC(mario, 0x24, 0x480);
        }
        HERO_PLAY_LOOP(mario, 0, 0x2035);
        self->state = cyclone_bros_mario_land;
    }
}

void cyclone_bros_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        play_sound(0x53, -1);
        HERO_RETURN_HOME(mario, 0x400);
    }
}

/* Where an enemy stands */
#define PLACE_X(part) ((part)->body.baseX / 0x100 + (part)->setup->ofsX)
#define PLACE_Y(part) ((part)->body.baseY / 0x100 + (part)->setup->ofsY)

/* Adds `key` to the keys if an enemy (`cand`) lies in its direction: `ahead` is how far, `side` how far off it */
#define FIND_ENEMY_TOWARDS(key, aheadOf, sideOf)         \
    {                                                    \
        s32 i;                                           \
                                                         \
        bestScore = 0x7FFFFFFF;                          \
        best = self->target;                             \
        for (i = 0; i < 6; i++)                          \
        {                                                \
            struct ActorPart *cand = gWorld->slots[i];   \
            s32 ahead = aheadOf;                         \
            s32 side = sideOf;                           \
            s32 score;                                   \
                                                         \
            if (cand->attackFlags.bits.untargetable)     \
                continue;                                \
            if (cand->body.mode.bits.side != SIDE_ENEMY) \
                continue;                                \
            score = ahead * ahead + side * side;         \
            if (ahead <= 0)                              \
                continue;                                \
            score = DIV(score, ahead);                   \
            if (bestScore <= score)                      \
                continue;                                \
            bestScore = score;                           \
            best = &cand->body;                          \
        }                                                \
        if (best != self->target)                        \
            keys |= key;                                 \
    }

/* Moves self's target to the nearest enemy in the direction held on the D-pad; without a target, any enemy. */
void cyclone_bros_pick_target(struct Actor *self)
{
    struct Actor *target = self->target;
    s32 along;
    s32 across;
    s32 fromX;
    s32 fromY;
    s32 bestScore;
    s32 slot;

    if (target == NULL || target->mode.bits.side != SIDE_ENEMY)
    {
        u32 seen = 0;
        s32 k;

        for (k = 0; k < 6; k++)
        {
            struct Actor *cand = &gWorld->slots[k]->body;

            if (cand->mode.bits.side == SIDE_ENEMY && !cand->part->attackFlags.bits.untargetable)
            {
                seen++;
                if (rand_below(seen, mt19937_next()) == 0)
                {
                    self->target = cand;
                }
            }
        }
    }
    else
    {
        if ((gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) == 0)
        {
            return;
        }
        fromX = target->baseX / 0x100 + target->part->setup->ofsX;
        fromY = target->baseY / 0x100 + target->part->setup->ofsY;
        bestScore = 0x7FFFFFFF;
        for (slot = 0; slot <= 5; slot++)
        {
            struct ActorPart *obj = gWorld->slots[slot];
            s32 dpad = gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN);

            switch (dpad)
            {
            case DPAD_UP:
                along = fromY - PLACE_Y(obj);
                across = PLACE_X(obj) - fromX;
                break;
            case DPAD_DOWN:
                along = PLACE_Y(obj) - fromY;
                across = PLACE_X(obj) - fromX;
                break;
            case DPAD_LEFT:
                along = fromX - PLACE_X(obj);
                across = PLACE_Y(obj) - fromY;
                break;
            case DPAD_RIGHT:
                along = PLACE_X(obj) - fromX;
                across = PLACE_Y(obj) - fromY;
                break;
            }
            if (!obj->attackFlags.bits.untargetable && obj->body.mode.bits.side == SIDE_ENEMY)
            {
                s32 score = along * along + across * across;

                if (along > 0)
                {
                    score = DIV(score, along);
                    if (bestScore > score)
                    {
                        bestScore = score;
                        self->target = &obj->body;
                    }
                }
            }
        }
    }
}

/* The D-pad keys that lead from self's target to another enemy */
u32 cyclone_bros_target_keys(struct Actor *self)
{
    u32 keys = 0;
    struct Actor *best = self->target;
    s32 fromX = best->baseX / 0x100 + best->part->setup->ofsX;
    s32 fromY = best->baseY / 0x100 + best->part->setup->ofsY;
    s32 bestScore;

    FIND_ENEMY_TOWARDS(DPAD_UP, fromY - PLACE_Y(cand), PLACE_X(cand) - fromX);
    FIND_ENEMY_TOWARDS(DPAD_DOWN, PLACE_Y(cand) - fromY, PLACE_X(cand) - fromX);
    FIND_ENEMY_TOWARDS(DPAD_LEFT, fromX - PLACE_X(cand), PLACE_Y(cand) - fromY);
    FIND_ENEMY_TOWARDS(DPAD_RIGHT, PLACE_X(cand) - fromX, PLACE_Y(cand) - fromY);
    return keys;
}

void cyclone_adv_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->mode.bits.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->drawDepth = luigi->drawDepth - 8;
    HERO_PLAY_LOOP(mario, 5, 0x2035);
    HERO_PLAY_LOOP(luigi, 5, 0x2064);
    self->state = cyclone_adv_get_ready;
}

void cyclone_adv_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.bits.animDone)
    {
        play_sound(0x88, -1);
        HERO_PLAY_LOOP(mario, 6, 0x2035);
        HERO_PLAY_LOOP(luigi, 6, 0x2064);
        HERO_START_PATH(luigi, 10);
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        self->state = cyclone_adv_swing;
    }
}

void cyclone_adv_swing(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 stepStart;
    s32 stepFull;
    s32 timerMode;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    stepStart = 0;
    stepFull = PATH_END;
    path_advance_flagged(luigi);

    if (luigi->progress < stepFull)
        luigi->flags.bits.absTarget = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, stepStart, 20, mario, luigi, target);
        PRESS_WINDOW(luigi, stepStart, stepFull, mario, A_BUTTON, -0x1C, -0xC, 2, -0x28, -0x18, mario, luigi,
                     target);
    }
    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_MISSED(luigi, stepFull, mario, A_BUTTON, -0x28, -0x18, mario, luigi, target);
    }
    timerMode = TIMING_RESULT(luigi);
    if (timerMode != TIMING_PENDING && step_in_window(luigi, stepStart, stepFull) &&
        timerMode > TIMING_MISSED)
    {
        SET_TIMING_RESULT(luigi, TIMING_PENDING);
        enter_state(self, cyclone_adv_good_swing);
        return;
    }

    if (luigi->flags.motion.done)
    {
        play_sound(0x32, -1);
        HERO_PLAY_ONCE(mario, 8, 0x2035);
        HERO_PLAY_ONCE(luigi, 8, 0x2064);
        HERO_START_PATH(luigi, 0x10);
        self->state = cyclone_adv_weak_hit;
    }
}

void cyclone_adv_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x63, -1);
        target->part->battleFlags.bits.staysUp = 0;
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(2) | HIT_AS_HAMMER |
                       HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0x71F, target, 0, 0x10);
        HERO_START_PATH(luigi, 20);
        self->state = cyclone_adv_weak_return;
    }
}

void cyclone_adv_weak_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void cyclone_adv_good_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(mario, 7, 0x2035);
    HERO_PLAY_ONCE(luigi, 7, 0x2064);
    HERO_START_PATH(luigi, 8);
    self->state = cyclone_adv_good_hit;
}

void cyclone_adv_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 effectId;

    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x55, -1);
        target->part->battleFlags.bits.staysUp = 0;
        SET_HIT_STATUS(luigi, 0x50, 0x100);
        resolve_contact_action(luigi, target, 0, 0,
                               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(3) |
                                   HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_DOWNS | HIT_POPUP_ON_BODY);
        luigi->count++;
        if (target->part->hp > 0 || target->part->battleFlags.bits.staysUp)
        {
            s32 x = AIM_X(target);
            s32 y = AIM_Y(target);
            u32 kind = target->part->template->status.byte >> 4;
            effectId = 0x2F6F;
            if (kind == 0)
            {
                effectId -= 0xDC;
            }
            effect_spawn_at(effectId, x, y, 0, target);
        }
        HERO_START_PATH(luigi, 20);
        self->state = cyclone_adv_good_return;
    }
}

void cyclone_adv_good_return(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(luigi);
    if (luigi->flags.motion.done)
    {
        play_sound(0x53, -1);

        HERO_RETURN_HOME(luigi, 0x400);

        HERO_RETURN_HOME(mario, 0x400);
    }
}

void cyclone_bros_mario_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.motion.done)
    {
        play_sound(0x2E, -1);
        HERO_PLAY_LOOP(mario, 0xA, 0x2035);
        self->state = cyclone_bros_mario_return;
    }
}

void cyclone_bros_missed_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.bits.animDone)
    {
        HERO_PLAY_ONCE(mario, 8, 0x2034);
        self->state = cyclone_bros_missed_return;
    }
}

void cyclone_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        self->state = cyclone_bros_wait_mario;
    }
}

/* The first state of Fire Bros. */
u32 fire_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, fire_bros_line_up);
    return 1;
}

void fire_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    gWorld->brosMove = BROS_FIRE;
    gWorld->mode.bits.advance = (gParty->bros[0].hintHand & 1) + (gParty->bros[0].advancedHand & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    play_sound(0x53, -1);

    if (ACTOR_ACTIVE(luigi))
    {
        path_set_end(luigi, battle_map_camera_x(tracked_obj()) + 0xC,
                     battle_map_camera_y(tracked_obj()) + 0x64, 0, -1);
        path_set_speed(luigi, 0x200);
    }
    luigi->targetY = (target->baseY / 0x100 << 16) | (u16)(luigi->baseY / 0x100);
    HERO_REST_AND_END(luigi);
    if (ACTOR_ACTIVE(mario))
    {
        path_set_end(mario, battle_map_camera_x(tracked_obj()) + 0x50,
                     battle_map_camera_y(tracked_obj()) + 0x64, 0, -1);
        path_set_speed(mario, 0x200);
    }
    mario->targetY = (target->baseY / 0x100 << 16) | (u16)(mario->baseY / 0x100);
    HERO_REST(mario);
    self->state = fire_bros_mario_arrive;
}
