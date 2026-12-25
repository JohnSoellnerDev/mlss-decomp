/* Cyclone Bros. (gLuigiBrosAttacks[4]): Luigi hammers Mario flat (B) and jumps on him; mashing A during the
 * jump winds Mario up. Then the two spin from enemy to enemy, each hit costing one turn of the winding, and
 * the D-pad picks the next enemy. The advanced form ends with a last blow (B, then A). */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/bros/body_steps.h"
#include "battle/bros/cyclone_bros.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/pair_start.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* ==========================================================================
 * The normal form
 * ========================================================================== */

/* The first state of Cyclone Bros. */
u32 cyclone_bros_start(struct Actor *self)
{
    START_HERO_ATTACK(self, cyclone_bros_line_up);
    return 1;
}

void cyclone_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_CYCLONE;
    gWorld->mode.advance = ((gParty->bros[PARTY_LUIGI].hintHammer >> 1) & 1) +
                           ((gParty->bros[PARTY_LUIGI].advancedHammer >> 1) & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    luigi->drawDepth = mario->drawDepth - 16;
    play_sound(SE_BRO_HURRY, -1);

    if (ACTOR_ACTIVE(mario))
    {
        AIM_NEAR_HOME(mario, 8, 16);
        path_set_speed(mario, FIXED(2));
    }

    HERO_PLAY_LOOP(mario, KNOCKBACK_SPIN_OVER, SPRITE_MARIO_KNOCKBACK);
    if (ACTOR_ACTIVE(mario))
    {
        mario->state = NULL;
        actor_finish_path(mario);
    }

    if (ACTOR_ACTIVE(luigi))
    {
        AIM_NEAR_HOME(luigi, -10, -16);
        path_set_speed(luigi, FIXED(2));
    }

    HERO_PLAY_LOOP(luigi, KNOCKBACK_SPIN_OVER, SPRITE_LUIGI_KNOCKBACK);
    self->state = cyclone_bros_luigi_arrive;
}

void cyclone_bros_wait_mario(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        HERO_START_PATH(luigi, 16);
        self->state = cyclone_bros_get_ready;
    }
}

void cyclone_bros_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_WHIRL, SPRITE_LUIGI_KNOCKBACK);
        HERO_STAND(mario);
        self->state = cyclone_bros_raise_hammer;
    }
}

void cyclone_bros_raise_hammer(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_WIND_UP, -1);
        HERO_PLAY_LOOP(luigi, LUIGI_KNOCKBACK_HOLD, SPRITE_LUIGI_KNOCKBACK);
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
    s32 pressEnd;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pressStart = 0;
    path_advance_flagged(luigi);

    TIMED_PRESS(luigi, pressStart, 40, pressStart, pressEnd, luigi, B_BUTTON, 0, 20, WORD_OK, 0, -40, mario,
                luigi, target);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, cyclone_bros_strike)

    if (!luigi->flags.arrived)
        return;

    HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_BREAK, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 7);
    self->state = cyclone_bros_missed_start;
}

/* Luigi knocks Mario over, then sideways into the target. */
void cyclone_bros_missed_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_COWER, SPRITE_MARIO_KNOCKBACK);
        effect_spawn_at(EFFECT_NONE, POS_PX(mario), mario);
        self->state = cyclone_bros_missed_swing;
    }
}

void cyclone_bros_missed_swing(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_SWING_HANDLE, SPRITE_LUIGI_KNOCKBACK);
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
    if (luigi->flags.arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, POS_PX(mario), mario);
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target) - 10, AIM_Y(target), TO_PIXELS(target->baseZ), -1);
            path_set_speed(mario, FIXED(4));
        }

        HERO_PLAY_LOOP(mario, MARIO_KNOCKBACK_STAGGER, SPRITE_MARIO_KNOCKBACK);
        self->state = cyclone_bros_missed_hit;
    }
}

void cyclone_bros_missed_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        HIT_TARGET(mario, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(0) | HIT_PIERCES |
                       HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(0, target, 0, 0);
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_FALL_FLAT, SPRITE_MARIO_KNOCKBACK);

        self->state = cyclone_bros_missed_recoil;
    }
}

void cyclone_bros_missed_recoil(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        if (mario->baseZ == 0)
        {
            if (ACTOR_ACTIVE(mario))
                mario->state = cyclone_bros_missed_return;
        }
        else
        {
            if (ACTOR_ACTIVE(mario))
            {
                path_set_end(mario, AIM_X(mario) - 58, AIM_Y(mario), 0, -1);
                SET_JUMP_ARC(mario, TO_PIXELS(mario->baseZ) + 8, FIXED(5));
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
    if (arc_top_reached(mario) && ACTOR_ACTIVE(mario))
    {
        HERO_SET_ACTION(mario, HERO_FALL);
        mario->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY_ONCE(mario, HERO_LAND, SPRITE_MARIO);
        effect_spawn_at(EFFECT_FALL_FLAT, POS_PX(mario), mario);
        self->state = cyclone_bros_missed_land;
    }
}

void cyclone_bros_missed_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void cyclone_bros_strike(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(luigi, LUIGI_KNOCKBACK_POUND, SPRITE_LUIGI_KNOCKBACK);
    HERO_START_PATH(luigi, 2);
    self->state = cyclone_bros_strike_wait;
}

void cyclone_bros_strike_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        effect_spawn_at(EFFECT_HIT_BRO, POS_PX(mario), mario);
        play_sound(SE_SOFT_LANDING, -1);
        HERO_START_PATH(mario, 24);
        self->state = cyclone_bros_flatten;
    }
}

void cyclone_bros_flatten(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);

    /* FIXED(1) is normal size */
    mario->sprite->scaleY = FIXED(1.0625) - mario->progress / 64;

    if (mario->flags.arrived)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(mario), AIM_Y(mario), 6, -1);
            SET_JUMP_ARC(luigi, 60, FIXED(3.6));
        }

        HERO_PLAY_LOOP(luigi, HAMMER_WAIT, SPRITE_LUIGI_HAMMER);
        mario->sprite->scaleY = FIXED(1);
        HERO_PLAY_LOOP(mario, CYCLONE_SPIN, SPRITE_MARIO_CYCLONE);
        effect_spawn_at(EFFECT_BOUNCE, POS_PX(mario), mario);
        mario->work.press.hits = 0;
        mario->work.press.stage = 1;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);

        self->state = cyclone_bros_wind_up;
    }
}

/* The turns that are left when the winding up reaches its second and its third picture */
#define TURNS_FAST(most)    DIV(most, 3)
#define TURNS_FASTEST(most) DIV((most) * 2 + 2, 3)

/* Luigi's jump onto the flat Mario. Each press of A counts, but the turns it winds up get ever more expensive
 * and end at 3, 6 or 9 by the level of the attack. */
void cyclone_bros_wind_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressStart;
    s32 pressEnd;
    s32 result;
    s32 limit;
    s32 firstMark;
    s32 secondMark;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_step(luigi);

    if (luigi->posZ < luigi->baseZ && TO_PIXELS(luigi->posZ) < 16)
        mario->sprite->scaleY = DIV(luigi->posZ, 16);

    if (luigi->progress < pressEnd)
        luigi->flags.arrived = 0;

    if (TIMING_RESULT(luigi) == TIMING_PENDING)
    {
        PRESS_SLOW_DOWN(luigi, 0, 40, mario, luigi, target);

        PRESS_FIRST(luigi, pressStart, pressEnd, mario, A_BUTTON, 22, 0);

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_MISSED_QUIET(luigi, pressEnd, mario, A_BUTTON, mario, luigi, target);
        }
    }

    result = TIMING_RESULT(luigi);

    if (GOOD_PRESS_IN(result, luigi, pressStart, pressEnd))
    {
        mario->work.press.hits++;
        SET_TIMING_RESULT(luigi, TIMING_PENDING);

        if (gWorld->turnFlags.brosLevel == 0)
        {
            limit = 3 - DIV(60, mario->work.press.hits + 20);
            if (limit > 3)
                limit = 3;

            firstMark = TURNS_FAST(3);
            secondMark = TURNS_FASTEST(3);
        }
        else if (gWorld->turnFlags.brosLevel == 1)
        {
            limit = 10 - DIV(200, mario->work.press.hits + 20);
            if (limit > 6)
                limit = 6;

            firstMark = TURNS_FAST(6);
            secondMark = TURNS_FASTEST(6);
        }
        else
        {
            limit = 13 - DIV(260, mario->work.press.hits + 20);
            if (limit > 9)
                limit = 9;

            firstMark = TURNS_FAST(9);
            secondMark = TURNS_FASTEST(9);
        }

        if (mario->work.press.stage < limit + 1)
        {
            mario->work.press.stage++;
            battle_word_show(WORD_GOOD, mario, 22, -24);
            if (mario->work.press.stage == firstMark + 1)
            {
                effect_spawn_at(EFFECT_BOUNCE, POS_PX(mario), mario);
                HERO_PLAY_LOOP(mario, CYCLONE_SPIN_FAST, SPRITE_MARIO_CYCLONE);
            }

            if (mario->work.press.stage == secondMark + 1)
            {
                effect_spawn_at(EFFECT_BOUNCE, POS_PX(mario), mario);
                HERO_PLAY_LOOP(mario, CYCLONE_SPIN_FASTEST, SPRITE_MARIO_CYCLONE);
            }
        }
    }

    if (luigi->flags.arrived)
    {
        body_speed_reset(mario, luigi, target);
        bros_undim_background();
        hero_hide_button(mario);
        luigi->posZ = mario->posZ - ((FIXED(1) - mario->sprite->scaleY) << 4);
        PLAY_SPRITE_FROM(luigi, mario->sprite->anim, SPRITE_LUIGI_CYCLONE, mario->sprite->frame);

        luigi->sprite->flags.mode = ANIM_LOOP;
        self->state = cyclone_bros_unroll;
    }
}

void cyclone_bros_unroll(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->scaleY < FIXED(1))
    {
        mario->sprite->scaleY += FIXED(0.0625);
        luigi->posZ += ONE_PIXEL; /* 1 pixel */

        if (mario->sprite->scaleY > FIXED(1))
        {
            mario->sprite->scaleY = FIXED(1);
            luigi->posZ = 0;
        }
    }
    else
    {
        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(target), AIM_Y(target), 0, -1);
            path_set_accel(mario, 0, FIXED(0.2));
        }

        play_sound(SE_QUAKE, -1);
        self->state = cyclone_bros_spin;
    }
}

/* The flight to the target and the hit. When no other enemy can be attacked, or the turns are over, the
 * target stays up even without HP. */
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
    PUT_AT_ACTOR(luigi, mario);
    if (!mario->flags.arrived)
    {
        mario->u.dx = mario->baseX - mario->posX;
        mario->dy = mario->baseY - mario->posY;
    }

    if (!mario->flags.arrived)
        return;

    effect_spawn_at(EFFECT_BOUNCE, POS_PX(mario), mario);
    mario->work.press.stage--;

    if (gWorld->turnFlags.brosLevel == 0)
    {
        first = TURNS_FAST(3);
        last = TURNS_FASTEST(3);
    }
    else if (gWorld->turnFlags.brosLevel == 1)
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
        HERO_PLAY_LOOP(mario, CYCLONE_SPIN_FAST, SPRITE_MARIO_CYCLONE);
        PLAY(luigi, mario->sprite->anim);
    }

    if (mario->work.press.stage == first)
    {
        HERO_PLAY_LOOP(mario, CYCLONE_SPIN, SPRITE_MARIO_CYCLONE);
        PLAY(luigi, mario->sprite->anim);
    }

    play_sound(SE_BUMP, -1);
    i = 0;
    while (1)
    {
        other = &gWorld->slots[i]->body;
        if (other != target && other->mode.side == SIDE_ENEMY && !other->part->attackFlags.untargetable)
            break;

        if (++i >= 6)
        {
            target->part->battleFlags.staysUp = 1;
            break;
        }
    }

    if (mario->work.press.stage <= 0)
        target->part->battleFlags.staysUp = 1;

    battle_word_show(WORD_GREAT, luigi, 0, -48);
    HIT_TARGET(mario, target,
               HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(1) | HIT_PIERCES |
                   HIT_REACHES | HIT_POPUP_ON_BODY);
    if (target->part->hp > 0 || target->part->battleFlags.staysUp)
    {
        switch (self->sprite->anim)
        {
        case 0:
            SPAWN_EFFECT_AT(EFFECT_GREAT_HIT, target, 0, 0);
            break;
        case 1:
            SPAWN_EFFECT_AT(EFFECT_GREAT_HIT_2, target, 0, 0);
            break;
        case 2:
            SPAWN_EFFECT_AT(EFFECT_GREAT_HIT_3, target, 0, 0);
            break;
        default:
            SPAWN_EFFECT_AT(0, target, 0, 0);
            break;
        }

        if (target->part->battleFlags.staysUp && target->part->hp <= 0)
            mario->work.press.stage = 0;
    }

    if (mario->work.press.stage <= 0)
    {
        mario->work.press.stage = 0;
        mario->u.dx = -SQRT((mario->u.dx / 64) * mario->u.dx + mario->dy * (mario->dy / 64)) * 8;
        mario->dy = 0;
        HERO_PLAY_LOOP(mario, CYCLONE_SPIN_SLOW, SPRITE_MARIO_CYCLONE);
        HERO_PLAY_LOOP(luigi, CYCLONE_SPIN_SLOW, SPRITE_LUIGI_CYCLONE);

        if (ACTOR_ACTIVE(self))
            self->state = cyclone_bros_slow_down;
    }
    else
    {
        mario->work.press.hits = 40;
        mario->work.vars[1] = cyclone_bros_target_keys(luigi);
        if (mario->work.vars[1] != 0)
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        self->state = cyclone_bros_pick_next;
    }
}

/* They drift back from the hit, slower and slower, while the D-pad picks the next target. */
void cyclone_bros_pick_next(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->work.vars[1] != 0)
        hero_show_button(luigi, mario->work.vars[1], 0, -48, BUTTON_TAP);

    mario->u.dx = mario->u.dx * 230 / 256;
    mario->dy = mario->dy * 230 / 256;
    mario->posX += mario->u.dx;
    luigi->posX = mario->posX;
    mario->posY += mario->dy;
    luigi->posY = mario->posY;

    if (mario->work.vars[1] != 0)
    {
        cyclone_bros_pick_target(luigi);

        if ((gSys.keys[1].held & (A_BUTTON | B_BUTTON | DPAD_ANY)) != 0)
        {
            mario->work.vars[1] = 0;
            if (mario->target != luigi->target)
                mario->target = luigi->target;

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
            self->state = cyclone_bros_unroll;
    }
}

void cyclone_bros_slow_down(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 stopX = mario->baseX + PIXELS(60);
    s32 pull = (target->baseX - stopX) * 25 / 256;

    mario->u.dx = mario->u.dx * 230 / 256;
    if (pull < mario->u.dx)
        mario->u.dx = (mario->u.dx + pull) / 2;
    mario->posX += mario->u.dx;
    luigi->posX = mario->posX;

    if (mario->u.dx >= -256)
    {
        HERO_PLAY_LOOP(mario, CYCLONE_STOP, SPRITE_MARIO_CYCLONE);
        HERO_PLAY_LOOP(luigi, LUIGI_HAMMER_SLOW_DOWN, SPRITE_LUIGI_HAMMER);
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
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_advance_flagged(luigi);

    if (gWorld->mode.advance != ADVANCE_NONE)
    {
        if (luigi->progress < pressEnd)
            luigi->flags.arrived = 0;

        if (TIMING_RESULT(luigi) == TIMING_PENDING)
        {
            PRESS_SLOW_DOWN(luigi, pressStart, 20, mario, luigi, target);

            PRESS_WINDOW_SHOWN(luigi, pressStart, pressEnd, luigi, PRESS_KEY_B_OR_BOTH, B_BUTTON, -24, -48,
                               WORD_ADVANCE, -43, -40, mario, luigi, target);

            if (TIMING_RESULT(luigi) == TIMING_PENDING)
            {
                PRESS_MISSED(luigi, pressEnd, luigi, PRESS_KEY_B_OR_BOTH, -43, -40, mario, luigi, target);
            }
        }

        ON_GOOD_PRESS(luigi, pressStart, pressEnd, cyclone_adv_start)
    }

    if (luigi->flags.arrived)
    {
        target->part->battleFlags.staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        HERO_START_PATH(mario, 10);
        if (ACTOR_ACTIVE(mario))
            mario->state = cyclone_bros_mario_drop;

        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(luigi))
        {
            path_set_end(luigi, AIM_X(luigi) - 50, AIM_Y(luigi) + 20, 0, -1);
            SET_JUMP_ARC(luigi, 40, FIXED(5));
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
    if (arc_top_reached(luigi) && ACTOR_ACTIVE(luigi))
    {
        HERO_SET_ACTION(luigi, HERO_FALL);
        luigi->sprite->flags.mode = ANIM_HOLD_LAST;
    }

    if (luigi->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT_ONCE(luigi, HERO_LAND);
        effect_spawn_at(EFFECT_FALL_FLAT, POS_PX(luigi), luigi);
        self->state = cyclone_bros_luigi_return;
    }
}

void cyclone_bros_luigi_return(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(luigi, FIXED(4));
    }
}

void cyclone_bros_mario_drop(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (ACTOR_ACTIVE(mario))
        {
            path_set_end(mario, AIM_X(mario) - 30, AIM_Y(mario) - 10, 0, -1);
            SET_JUMP_ARC(mario, 36, FIXED(4.5));
        }

        HERO_PLAY_LOOP(mario, CYCLONE_SPIN, SPRITE_MARIO_CYCLONE);
        self->state = cyclone_bros_mario_land;
    }
}

void cyclone_bros_mario_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* Where an enemy stands */
#define PLACE_X(part) (TO_PIXELS((part)->body.baseX) + (part)->setup->ofsX)
#define PLACE_Y(part) (TO_PIXELS((part)->body.baseY) + (part)->setup->ofsY)

/* Adds `key` to the keys if an enemy (`cand`) lies in its direction: `ahead` is how far, `side` how far off
 * it */
#define FIND_ENEMY_TOWARDS(key, aheadOf, sideOf)       \
    {                                                  \
        s32 i;                                         \
                                                       \
        bestScore = S32_MAX;                           \
        best = self->target;                           \
        for (i = 0; i < 6; i++)                        \
        {                                              \
            struct ActorPart *cand = gWorld->slots[i]; \
            s32 ahead = aheadOf;                       \
            s32 side = sideOf;                         \
            s32 score;                                 \
                                                       \
            if (cand->attackFlags.untargetable)        \
                continue;                              \
            if (cand->body.mode.side != SIDE_ENEMY)    \
                continue;                              \
                                                       \
            score = ahead * ahead + side * side;       \
            if (ahead <= 0)                            \
                continue;                              \
                                                       \
            score = DIV(score, ahead);                 \
            if (bestScore <= score)                    \
                continue;                              \
                                                       \
            bestScore = score;                         \
            best = &cand->body;                        \
        }                                              \
                                                       \
        if (best != self->target)                      \
            keys |= key;                               \
    }

/* Moves self's target to the nearest enemy in the direction held on the D-pad; without a target, any
 * enemy. */
void cyclone_bros_pick_target(struct Actor *self)
{
    struct Actor *target = self->target;
    s32 along;
    s32 across;
    s32 fromX;
    s32 fromY;
    s32 bestScore;
    s32 slot;

    if (target == NULL || target->mode.side != SIDE_ENEMY)
    {
        u32 seen = 0;
        s32 k;

        for (k = 0; k < 6; k++)
        {
            struct Actor *cand = &gWorld->slots[k]->body;

            if (cand->mode.side == SIDE_ENEMY && !cand->part->attackFlags.untargetable)
            {
                seen++;
                if (rand_below(seen, mt19937_next()) == 0)
                    self->target = cand;
            }
        }
    }
    else
    {
        if ((gSys.keys[1].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) == 0)
            return;

        fromX = TO_PIXELS(target->baseX) + target->part->setup->ofsX;
        fromY = TO_PIXELS(target->baseY) + target->part->setup->ofsY;
        bestScore = S32_MAX;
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

            if (!obj->attackFlags.untargetable && obj->body.mode.side == SIDE_ENEMY)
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
    s32 fromX = TO_PIXELS(best->baseX) + best->part->setup->ofsX;
    s32 fromY = TO_PIXELS(best->baseY) + best->part->setup->ofsY;
    s32 bestScore;

    FIND_ENEMY_TOWARDS(DPAD_UP, fromY - PLACE_Y(cand), PLACE_X(cand) - fromX);
    FIND_ENEMY_TOWARDS(DPAD_DOWN, PLACE_Y(cand) - fromY, PLACE_X(cand) - fromX);
    FIND_ENEMY_TOWARDS(DPAD_LEFT, fromX - PLACE_X(cand), PLACE_Y(cand) - fromY);
    FIND_ENEMY_TOWARDS(DPAD_RIGHT, PLACE_X(cand) - fromX, PLACE_Y(cand) - fromY);

    return keys;
}

/* ==========================================================================
 * The advanced form
 * ========================================================================== */

void cyclone_adv_start(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->mode.advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    mario->drawDepth = luigi->drawDepth - 8;
    HERO_PLAY_LOOP(mario, CYCLONE_LIFT, SPRITE_MARIO_CYCLONE);
    HERO_PLAY_LOOP(luigi, CYCLONE_LIFT, SPRITE_LUIGI_CYCLONE);

    self->state = cyclone_adv_get_ready;
}

void cyclone_adv_get_ready(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->flags.animDone)
    {
        play_sound(SE_WIND_UP, -1);
        HERO_PLAY_LOOP(mario, CYCLONE_HOLD_UP, SPRITE_MARIO_CYCLONE);
        HERO_PLAY_LOOP(luigi, CYCLONE_HOLD_UP, SPRITE_LUIGI_CYCLONE);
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
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = 0;
    pressEnd = PATH_END;
    path_advance_flagged(luigi);

    TIMED_PRESS(luigi, pressStart, 20, pressStart, pressEnd, mario, A_BUTTON, -28, -12, WORD_GREAT, -40, -24,
                mario, luigi, target);
    ON_GOOD_PRESS(luigi, pressStart, pressEnd, cyclone_adv_good_swing)

    if (luigi->flags.arrived)
    {
        play_sound(SE_MISS, -1);
        HERO_PLAY_ONCE(mario, CYCLONE_POUND_BREAK, SPRITE_MARIO_CYCLONE);
        HERO_PLAY_ONCE(luigi, CYCLONE_POUND_BREAK, SPRITE_LUIGI_CYCLONE);
        HERO_START_PATH(luigi, 16);

        self->state = cyclone_adv_weak_hit;
    }
}

void cyclone_adv_weak_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_HIT, -1);
        target->part->battleFlags.staysUp = 0;
        HIT_TARGET(luigi, target,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(2) | HIT_AS_HAMMER |
                       HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        SPAWN_HIT_EFFECT_AT(EFFECT_PUFF_RING_HIT, target, 0, 16);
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
    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

void cyclone_adv_good_swing(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY_ONCE(mario, CYCLONE_POUND, SPRITE_MARIO_CYCLONE);
    HERO_PLAY_ONCE(luigi, CYCLONE_POUND, SPRITE_LUIGI_CYCLONE);
    HERO_START_PATH(luigi, 8);
    self->state = cyclone_adv_good_hit;
}

void cyclone_adv_good_hit(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    u32 effectId;

    path_advance_flagged(luigi);
    if (luigi->flags.arrived)
    {
        play_sound(SE_BUMP, -1);
        target->part->battleFlags.staysUp = 0;
        SET_HIT_STATUS(luigi, 80, FIXED(1));
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_SECOND | HIT_STEP(3) | HIT_AS_HAMMER |
                           HIT_PIERCES | HIT_REACHES | HIT_DOWNS | HIT_POPUP_ON_BODY);
        luigi->count++;

        if (target->part->hp > 0 || target->part->battleFlags.staysUp)
        {
            s32 x = AIM_X(target);
            s32 y = AIM_Y(target);
            u32 kind = target->part->template->status >> 4; /* DOWN_CLASS, but IS_MAIN_PART counts, too */

            effectId = EFFECT_GREAT_HIT_LAST;
            if (kind == 0)
                effectId -= EFFECT_GREAT_HIT_LAST - EFFECT_GREAT_HIT_3;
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
    if (luigi->flags.arrived)
    {
        play_sound(SE_BRO_HURRY, -1);

        HERO_RETURN_HOME(luigi, FIXED(4));

        HERO_RETURN_HOME(mario, FIXED(4));
    }
}

/* ==========================================================================
 * Landings of the normal form
 * ========================================================================== */

void cyclone_bros_mario_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->flags.arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY_LOOP(mario, CYCLONE_STRETCH, SPRITE_MARIO_CYCLONE);
        self->state = cyclone_bros_mario_return;
    }
}

void cyclone_bros_missed_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->flags.animDone)
    {
        HERO_PLAY_ONCE(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK);
        self->state = cyclone_bros_missed_return;
    }
}

void cyclone_bros_luigi_arrive(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.arrived)
        self->state = cyclone_bros_wait_mario;
}
