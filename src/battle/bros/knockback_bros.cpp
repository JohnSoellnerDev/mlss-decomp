/* Knockback Bros. (gLuigiBrosAttacks[3]): Luigi hammers Mario flat (B), bats him at the target (B), and Mario
 * kicks himself off it (A). A while Mario is flat starts the advanced form, in which Luigi bats him back
 * time and again, in rounds of A and B with ever other windows. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_engine.h"
#include "struct/sound_ids.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/knockback_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"
#include "battle/battle_draw.h"

/* When A has to be pressed for Mario's kicks (from, to): in the first rounds, and the bounds of the random
 * times after them */
s8 gKnockbackKickFirst[] = {
#include "data/battle/bros/knockback_bros/gKnockbackKickFirst.inc"
};

s8 gKnockbackKickRange[] = {
#include "data/battle/bros/knockback_bros/gKnockbackKickRange.inc"
};

/* The same for B and Luigi's blows */
s8 gKnockbackBatFirst[] = {
#include "data/battle/bros/knockback_bros/gKnockbackBatFirst.inc"
};

s8 gKnockbackBatRange[] = {
#include "data/battle/bros/knockback_bros/gKnockbackBatRange.inc"
};

/* The most rounds of the advanced form at each Bros. level (0: no limit) */
u8 gKnockbackMaxRounds[] = {
#include "data/battle/bros/knockback_bros/gKnockbackMaxRounds.inc"
};

static void knockback_bros_line_up(Actor *self);
static void knockback_bros_luigi_arrive(Actor *self);
static void knockback_bros_wait_mario(Actor *self);
static void knockback_bros_get_ready(Actor *self);
static void knockback_bros_raise_hammer(Actor *self);
static void knockback_bros_hammer_mario(Actor *self);
static void knockback_bros_missed_start(Actor *self);
static void knockback_bros_missed_swing(Actor *self);

static void knockback_bros_missed_push(Actor *self);
static void knockback_bros_missed_hit(Actor *self);
static void knockback_bros_missed_recoil(Actor *self);
static void knockback_bros_missed_fall(Actor *self);
static void knockback_bros_missed_land(Actor *self);
static void knockback_bros_missed_return(Actor *self);
static void knockback_bros_strike(Actor *self);
static void knockback_bros_strike_wait(Actor *self);

static void knockback_bros_flatten(Actor *self);
static void knockback_bros_draw_back(Actor *self);
static void knockback_bros_swing(Actor *self);
static void knockback_bros_bat(Actor *self);
static void knockback_bros_weak_fly(Actor *self);
static void knockback_bros_weak_hit(Actor *self);
static void knockback_bros_weak_land(Actor *self);
static void knockback_bros_weak_return(Actor *self);

static void knockback_adv_start(Actor *self);
static void knockback_adv_draw_back(Actor *self);
static void knockback_adv_swing(Actor *self);
static void knockback_adv_bat(Actor *self);
static void knockback_adv_weak_hit(Actor *self);
static void knockback_adv_weak_land(Actor *self);
static void knockback_adv_weak_return(Actor *self);

static void knockback_bros_shoot(Actor *self);
static void knockback_bros_fly(Actor *self);
static void knockback_bros_fly_on(Actor *self);
static void knockback_bros_land(Actor *self);
static void knockback_bros_return(Actor *self);
static void knockback_adv_shoot(Actor *self);
static void knockback_adv_fly(Actor *self);
static void knockback_adv_fly_on(Actor *self);

static void knockback_adv_short_recoil(Actor *self);
static void knockback_adv_short_land(Actor *self);
static void knockback_adv_short_return(Actor *self);
static void knockback_adv_kick(Actor *self);
static void knockback_adv_rebound(Actor *self);
static void knockback_adv_bat_back(Actor *self);
static void knockback_adv_drop_return(Actor *self);

static void knockback_adv_shoot_again(Actor *self);
static void knockback_adv_shoot_wait(Actor *self);
static void knockback_adv_fly_again(Actor *self);
static void knockback_adv_fly_on_again(Actor *self);
static void knockback_adv_finish(Actor *self);
static void knockback_adv_finish_recoil(Actor *self);
static void knockback_adv_finish_land(Actor *self);
static void knockback_adv_finish_return(Actor *self);

/* ==========================================================================
 * Knockback Bros: the start and raising the hammer
 * ========================================================================== */

/* The first state of Knockback Bros. */
bool knockback_bros_start(Actor *self)
{
    BroStats *stats = hero_stats(self);

    self->part->damageScale = stats->jumpScale;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    luigi->target = target;

    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;

    target->motionSpeed = Q8(1.0);
    luigi->motionSpeed = Q8(1.0);
    mario->motionSpeed = Q8(1.0);
    self->state = knockback_bros_line_up;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void knockback_bros_line_up(Actor *self)
{
    gWorld->brosMove = BROS_KNOCKBACK;
    gWorld->advance =
        (gParty->bros[PARTY_LUIGI].hintHammer & 1) + (gParty->bros[PARTY_LUIGI].advancedHammer & 1) * 2;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_WIND_UP, -1);

    HERO_GO_TO(mario, mario->part->homeX / ONE_PIXEL + 8, mario->part->homeY / ONE_PIXEL + 16,
               mario->part->homeZ / ONE_PIXEL, Q8(2.0));
    HERO_PLAY(mario, KNOCKBACK_SPIN_OVER, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);

    if (IN_PLAY(mario))
    {
        mario->state = NULL;
        actor_finish_path(mario);
    }

    HERO_GO_TO(luigi, luigi->part->homeX / ONE_PIXEL - 10, luigi->part->homeY / ONE_PIXEL - 16,
               luigi->part->homeZ / ONE_PIXEL, Q8(2.0));
    HERO_PLAY(luigi, KNOCKBACK_SPIN_OVER, SPRITE_LUIGI_KNOCKBACK, ANIM_LOOP);
    self->state = knockback_bros_luigi_arrive;
}

static void knockback_bros_luigi_arrive(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->arrived)
        self->state = knockback_bros_wait_mario;
}

static void knockback_bros_wait_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        luigi->path_start(16);
        self->state = knockback_bros_get_ready;
    }
}

static void knockback_bros_get_ready(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(luigi, LUIGI_KNOCKBACK_WHIRL, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
        HERO_STAND_STILL(mario);
        self->state = knockback_bros_raise_hammer;
    }
}

static void knockback_bros_raise_hammer(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_PLAY(luigi, LUIGI_KNOCKBACK_HOLD, SPRITE_LUIGI_KNOCKBACK, ANIM_LOOP);
        luigi->path_start(20);
        luigi->timing &= 0xFFF;
        self->state = knockback_bros_hammer_mario;
    }
}

/* ==========================================================================
 * Luigi's hammer hit on Mario: presses and misses
 * ========================================================================== */

/* Luigi swings the hammer at Mario: a press of B in time hits, a miss knocks Mario over. */
static void knockback_bros_hammer_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;
    path_advance_flagged(luigi);

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the B button shows for Luigi */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, 20, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_OK, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: the swing misses */
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (luigi->progress <= pressEnd)
        {
            /* a press that is not in time misses */
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    /* a good press: the strike starts */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = knockback_bros_strike;
        self->state(self);
        return;
    }

    /* the swing is over without a hit: Luigi knocks Mario over */
    if (!luigi->arrived)
        return;

    HERO_PLAY(luigi, LUIGI_KNOCKBACK_BREAK, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
    luigi->path_start(7);
    self->state = knockback_bros_missed_start;
}

/* Luigi knocks Mario over, then sideways into the target. */
static void knockback_bros_missed_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        HERO_PLAY(mario, MARIO_KNOCKBACK_COWER, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        effect_spawn_at(EFFECT_NONE, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        self->state = knockback_bros_missed_swing;
    }
}

static void knockback_bros_missed_swing(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(luigi, LUIGI_KNOCKBACK_SWING_HANDLE, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
        luigi->path_start(35);
        self->state = knockback_bros_missed_push;
    }
}

static void knockback_bros_missed_push(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_GO_TO(mario, target->aim_x() - 10, target->aim_y(), 0, Q8(4.0));

        HERO_PLAY(mario, MARIO_KNOCKBACK_STAGGER, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        self->state = knockback_bros_missed_hit;
    }
}

static void knockback_bros_missed_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(KNOCKBACK_HIT_MISSED) |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_GROUND);
        mario->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT, target->aim_x() + 4, target->aim_y(), 16, target);
        }

        HERO_PLAY(mario, MARIO_KNOCKBACK_FALL_FLAT, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_bros_missed_recoil;
    }
}

static void knockback_bros_missed_recoil(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (mario->baseZ == 0)
        {
            if (IN_PLAY(mario))
                mario->state = knockback_bros_missed_return;
        }
        else
        {
            HERO_JUMP_TO(mario, mario->aim_x() - 58, mario->aim_y(), 0, mario->baseZ / ONE_PIXEL + 8,
                         Q8(5.0));
            mario->timing &= 0xFFF;
            self->state = knockback_bros_missed_fall;
        }
    }
}

static void knockback_bros_missed_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->step_reached_at(parabola_top(mario->dhStep, mario->ground)) && IN_PLAY(mario))
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (mario->arrived)
    {
        HERO_PLAY(mario, HERO_LAND, SPRITE_MARIO, ANIM_HOLD_LAST);
        effect_spawn_at(EFFECT_FALL_FLAT, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        self->state = knockback_bros_missed_land;
    }
}

static void knockback_bros_missed_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_bros_missed_return;
    }
}

static void knockback_bros_missed_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void knockback_bros_strike(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY(luigi, LUIGI_KNOCKBACK_POUND, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
    luigi->path_start(2);
    self->state = knockback_bros_strike_wait;
}

static void knockback_bros_strike_wait(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_SOFT_LANDING, -1);
        mario->path_start(24);
        mario->timing &= 0xFFF;
        self->state = knockback_bros_flatten;
    }
}

/* ==========================================================================
 * Mario flattens: the press for the advanced form
 * ========================================================================== */

/* Mario shrinks flat; meanwhile A starts the advanced form. */
static void knockback_bros_flatten(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 end = PATH_END;
    s32 pressStart = 0;
    s32 full = PATH_END;
    path_advance_flagged(mario);
    mario->sprite->scaleY = Q8(1.0625) - mario->progress / 64;

    /* the advanced form is only there when it is known or hinted */
    if (gWorld->advance != ADVANCE_NONE)
    {
        if (mario->progress < end)
            mario->arrived = 0;

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (gWorld->advance != ADVANCE_NONE && mario->step_reached(0))
            {
                body_speed_slow(mario, luigi, target, 20);
                bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
            }

            /* The window in which Mario's button leads on in the advanced form */
            if (mario->step_in_window(pressStart, full))
            {
                /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else
                 * only a glimpse */
                if (gWorld->advance == ADVANCE_KNOWN)
                    hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
                else if (gWorld->advance == ADVANCE_HINT)
                    hero_show_button(mario, BUTTON_IF_LEARNED, 24, 0, BUTTON_TAP);

                /* a press of A: the word ADVANCE shows, and it counts as a hit */
                if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
                {
                    battle_word_show(WORD_ADVANCE, mario, 22, 0);
                    hero_hide_button(mario);
                    gWorld->pressDone |= A_BUTTON;

                    if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                    {
                        body_speed_slow(mario, luigi, target, 100);
                        bros_undim_background();
                    }

                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_HIT << 12;
                }
            }

            if (mario->timing >> 12 == TIMING_PENDING)
            {
                /* no press until the end: a miss */
                if (mario->step_reached(end))
                {
                    gWorld->pressDone |= A_BUTTON;
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                    hero_hide_button(mario);
                }
                else if (mario->progress <= end)
                {
                    if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                        (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
                    {
                        gWorld->pressDone |= A_BUTTON;

                        if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                        {
                            mario->timing &= 0xFFF;
                            mario->timing |= TIMING_MISSED << 12;
                            body_speed_slow(mario, luigi, target, 100);

                            bros_undim_background();
                            hero_hide_button(mario);
                            battle_word_show(WORD_MISS, mario, 22, 0);
                        }
                    }
                }
            }
        }

        /* a good press: the advanced form starts */
        s32 result = mario->timing >> 12;
        if (result != TIMING_PENDING && mario->step_in_window(pressStart, full) && result > TIMING_MISSED)
        {
            mario->timing &= 0xFFF;
            self->state = knockback_adv_start;
            self->state(self);
            return;
        }
    }

    if (!mario->arrived)
        return;

    mario->sprite->scaleY = Q8(1.0);
    HERO_PLAY(mario, MARIO_KNOCKBACK_FLATTENED, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_KNOCKBACK_LIFT, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
    self->state = knockback_bros_draw_back;
}

static void knockback_bros_draw_back(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_PLAY(luigi, LUIGI_KNOCKBACK_TURN, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_bros_swing;
    }
}

static void knockback_bros_swing(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(luigi, LUIGI_KNOCKBACK_BAT_AGAIN, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
        mario->path_start(10);
        mario->timing &= 0xFFF;
        self->state = knockback_bros_bat;
    }
}

/* ==========================================================================
 * Mario's bat hit: the press and the weak hit
 * ========================================================================== */

/* Luigi bats Mario: a press of B in time sends Mario flying at the target, otherwise he jumps over it. */
static void knockback_bros_bat(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_advance_flagged(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -8;
    pressEnd += perFrame * 2;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the B window: from 8 steps before to 2 steps after the end of Mario's way */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the B button shows for Luigi */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 20, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press by the end of the window: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    /* a good press: Mario is shot at the target */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = knockback_bros_shoot;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    /* not hit in time: Mario jumps over the target instead */
    play_sound(SE_HAMMER_HIT, -1);

    if (IN_PLAY(mario))
    {
        path_set_end(mario, target->aim_x() - 10, target->aim_y() + 3, target->aim_z() - 21, -1);
        mario->jump_over(target, -5);
        path_set_jump_speed(mario, Q8(6.0));
    }

    HERO_PLAY(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
    mario->timing &= 0xFFF;
    self->state = knockback_bros_weak_fly;
}

static void knockback_bros_weak_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        self->state = knockback_bros_weak_hit;
    }
}

/* Mario hits the target with a weak blow, then rolls back to his place. */
static void knockback_bros_weak_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(KNOCKBACK_HIT_WEAK) |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        /* a target still up or still alive gets the weak-hit effect */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT, target->aim_x() + 4, target->aim_y(), 16, target);
        }

        /* Mario jumps back home, rolling */
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL + 9, mario->part->homeY / ONE_PIXEL + 16,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 32, Q8(4.0));
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        self->state = knockback_bros_weak_land;
    }
}

static void knockback_bros_weak_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_bros_weak_return;
    }
}

static void knockback_bros_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void knockback_adv_start(Actor *self)
{
    gWorld->advance = ADVANCE_RUNNING;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    mario->sprite->scaleY = Q8(1.0);
    HERO_PLAY(mario, MARIO_KNOCKBACK_BOUNCE, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_KNOCKBACK_LIFT, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
    self->state = knockback_adv_draw_back;
}

static void knockback_adv_draw_back(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_PLAY(luigi, LUIGI_KNOCKBACK_TURN, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_adv_swing;
    }
}

static void knockback_adv_swing(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(luigi, LUIGI_KNOCKBACK_BAT_AGAIN, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
        mario->path_start(10);
        mario->timing &= 0xFFF;
        self->state = knockback_adv_bat;
    }
}

/* ==========================================================================
 * Advanced form: Luigi's bat and the weak hit
 * ========================================================================== */

/* Advanced form: Luigi bats Mario; a press of B in time starts the rounds, else a weak hit follows. */
static void knockback_adv_bat(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_advance_flagged(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -8;
    pressEnd += perFrame * 2;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the B button shows for Luigi */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 0, -40);
                }
            }
        }
    }

    /* a good press: the rounds of the advanced form start */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = knockback_adv_shoot;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    /* no good press: Mario goes to the target for a weak hit */
    play_sound(SE_HAMMER_HIT, -1);
    HERO_GO_TO(mario, target->aim_x() - 10, target->aim_y() + 3, target->aim_z() - 21, Q8(6.0));
    HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
    self->state = knockback_adv_weak_hit;
}

/* Mario hits the target with a weak blow in the advanced form, then rolls back to his place. */
static void knockback_adv_weak_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(KNOCKBACK_HIT_WEAK) |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        /* a target still up or still alive gets the weak-hit effect */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT_2, target->aim_x() + 6, target->aim_y(), 20, target);
        }

        /* Mario jumps back home, rolling */
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL + 9, mario->part->homeY / ONE_PIXEL + 16,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 32, Q8(4.0));
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        self->state = knockback_adv_weak_land;
    }
}

static void knockback_adv_weak_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_adv_weak_return;
    }
}

static void knockback_adv_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void knockback_bros_shoot(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    effect_spawn_at(EFFECT_HIT_BRO, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL + 8, mario);

    if (IN_PLAY(mario))
    {
        path_set_end(mario, target->aim_x() - 10, target->aim_y() + 3, target->aim_z() - 21, -1);
        mario->jump_over(target, 12);
        path_set_jump_speed(mario, Q8(6.0));
    }

    HERO_PLAY(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
    mario->timing &= 0xFFF;
    self->state = knockback_bros_fly;
}

/* ==========================================================================
 * Mario flies through the air: presses in flight
 * ========================================================================== */

/* The press can already come while Mario still unrolls ... */
static void knockback_bros_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -6;
    pressEnd += perFrame * 4;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the A button shows for Mario */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    /* the blow is stronger for a good press than for a weak one */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  HIT_GRADE(KNOCKBACK_HIT_FLY_GOOD);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  HIT_GRADE(KNOCKBACK_HIT_FLY_WEAK);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->pos.count++;

        /* a blow that does not pierce stops Mario, and he comes back home */
        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GREAT_HIT_2, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, mario->pos.x / ONE_PIXEL + 4, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL + 20, target);

        mario->timing &= 0xFFF;
        mario->arrived = 1;
    }

    /* the flight picture has ended: Mario rolls on */
    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        mario->timing &= 0xFFF;
        self->state = knockback_bros_fly_on;
    }
}

/* ... or in the rest of the flight. */
static void knockback_bros_fly_on(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -6;
    pressEnd += perFrame * 4;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the A button shows for Mario */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    /* a good press hits harder than a weak one */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  HIT_GRADE(KNOCKBACK_HIT_FLY_GOOD);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY) |
                  HIT_GRADE(KNOCKBACK_HIT_FLY_WEAK);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->pos.count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GREAT_HIT_2, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, mario->pos.x / ONE_PIXEL + 4, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL + 20, target);

        mario->timing &= 0xFFF;
        mario->arrived = 1;
    }

    /* Mario reaches the end of his way: a bump sound */
    if (mario->step_reached(PATH_END))
        play_sound(SE_BUMP, -1);

    /* Mario has come down: the hit sound, then he rolls and jumps home */
    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL + 9, mario->part->homeY / ONE_PIXEL + 16,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 32, Q8(4.0));
        self->state = knockback_bros_land;
    }
}

static void knockback_bros_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_bros_return;
    }
}

static void knockback_bros_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* ==========================================================================
 * Advanced form: Mario's flights and presses
 * ========================================================================== */

/* Mario is shot at the target in the advanced form; the press times of the next round are set now. */
static void knockback_adv_shoot(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    /* When the button of the next round has to be pressed (dy: from this frame on, dh: up to this one): fixed
     * for the first rounds, random after */
    s32 round = mario->timing & 0xFFF;

    if (round < 4)
    {
        mario->dy = gKnockbackKickFirst[round * 2];
        mario->dh = gKnockbackKickFirst[(mario->timing & 0xFFF) * 2 + 1];
    }
    else
    {
        const s8 *bounds = gKnockbackKickRange;

        /* the random time lies between the two bounds, in whichever order they are */
        if (bounds[0] < bounds[2])
            mario->dy = bounds[0] + rand_below(bounds[2] - bounds[0], mt19937_next());
        else
            mario->dy = bounds[2] + rand_below(bounds[0] - bounds[2], mt19937_next());

        /* the same for the other bounds */
        if (bounds[1] < bounds[3])
            mario->dh = bounds[1] + rand_below(bounds[3] - bounds[1], mt19937_next());
        else
            mario->dh = bounds[3] + rand_below(bounds[1] - bounds[3], mt19937_next());
    }

    /* the hit sparks on Mario, and he is sent at the target */
    effect_spawn_at(EFFECT_HIT_BRO, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL + 8, mario);
    HERO_GO_TO(mario, target->aim_x() - 10, target->aim_y() + 3, target->aim_z() - 21, Q8(6.0));

    HERO_PLAY(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
    mario->timing &= 0xFFF;
    self->state = knockback_adv_fly;
}

/* Mario flies at the target: a press of A in time makes him kick off, otherwise he rolls on. */
static void knockback_adv_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the A button shows for Mario */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    /* a good press: Mario kicks off the target */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = knockback_adv_kick;
        self->state(self);
        return;
    }

    /* the flight picture has ended: Mario rolls on */
    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        mario->timing &= 0xFFF;
        self->state = knockback_adv_fly_on;
    }
}

/* Mario flies on in the advanced form. A press in time still makes him kick off; on arrival he hits the
 * target. */
static void knockback_adv_fly_on(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    s32 pathEnd = PATH_END;

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the A button shows for Mario */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* no press until the end: a miss */
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    /* a good press: Mario kicks off the target */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = knockback_adv_kick;
        self->state(self);
        return;
    }

    /* Mario reaches the end of his way: a bump sound */
    if (mario->step_reached(PATH_END))
        play_sound(SE_BUMP, -1);

    /* Mario has arrived: his hit lands on the target */
    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(KNOCKBACK_HIT_ADV_FLY) |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT_3, target->aim_x() + 6, target->aim_y(), 20, target);
        }

        HERO_PLAY(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_adv_short_recoil;
    }
}

static void knockback_adv_short_recoil(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL + 9, mario->part->homeY / ONE_PIXEL + 16,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 32, Q8(4.0));
        self->state = knockback_adv_short_land;
    }
}

static void knockback_adv_short_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_adv_short_return;
    }
}

static void knockback_adv_short_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* ==========================================================================
 * Advanced form: the kick off the target
 * ========================================================================== */

/* Mario kicks himself off the target; picks the window for Luigi's next blow. */
static void knockback_adv_kick(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    /* the target is held up, so it stays up */
    target->part->staysUp = 1;
    mario->timing++;

    s32 round = mario->timing & 0xFFF;

    /* the first five rounds use the fixed table */
    if (round < 5)
    {
        mario->dy = gKnockbackBatFirst[round * 2];
        mario->dh = gKnockbackBatFirst[(mario->timing & 0xFFF) * 2 + 1];
    }
    else
    {
        const s8 *bounds = gKnockbackBatRange;

        if (bounds[0] < bounds[2])
            mario->dy = bounds[0] + rand_below(bounds[2] - bounds[0], mt19937_next());
        else
            mario->dy = bounds[2] + rand_below(bounds[0] - bounds[2], mt19937_next());

        if (bounds[1] < bounds[3])
            mario->dh = bounds[1] + rand_below(bounds[3] - bounds[1], mt19937_next());
        else
            mario->dh = bounds[3] + rand_below(bounds[1] - bounds[3], mt19937_next());
    }

    mario->statusArg = 0;
    mario->statusExtra = Q8(1.0);
    bro_attack_hit(mario, target, 0, 0,
                   HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(KNOCKBACK_HIT_ADV_KICK) |
                       HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
    mario->pos.count++;

    /* a great hit effect shows if the target is still there or staying up */
    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_GREAT_HIT_3, target->aim_x(), target->aim_y(), 0, target);
    }

    /* Mario goes into the tuck pose and then rebounds */
    HERO_PLAY(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
    self->state = knockback_adv_rebound;
}

/* Back to Luigi, unless these were the most rounds this Bros. level allows (0: no end) */
static void knockback_adv_rebound(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        s32 limit = gKnockbackMaxRounds[gWorld->brosLevel];

        if (limit != 0 && limit <= (mario->timing & 0xFFF))
        {
            if (IN_PLAY(self))
                self->state = knockback_adv_finish;
        }
        else
        {
            HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL + 9, mario->part->homeY / ONE_PIXEL + 16,
                         mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 32, Q8(4.0));
            HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
            mario->timing &= 0xFFF;
            self->state = knockback_adv_bat_back;
        }
    }
}

/* ==========================================================================
 * Advanced form: Luigi bats Mario back
 * ========================================================================== */

/* Luigi bats Mario back: a good press of B starts the next round; without one the target drops. */
static void knockback_adv_bat_back(Actor *self)
{
    s32 pressStart;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    path_step(mario);
    s32 oldMode = (mario->timing >> 12) & 0xF;
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -20;
    pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    s32 pathEnd = PATH_END;

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* only while the press is still open */
    if (((mario->timing >> 12) & 0xF) == 0)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the B button shows for Luigi */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, -24, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 0, -40);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            /* no press until the end: a miss */
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
                body_speed_slow(mario, luigi, target, 100);
                bros_undim_background();
                hero_hide_button(luigi);
            }
            else if (mario->progress <= pressEnd)
            {
                if ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                    (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
                {
                    gWorld->pressDone |= B_BUTTON;

                    if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                    {
                        mario->timing &= 0xFFF;
                        mario->timing |= TIMING_MISSED << 12;
                        body_speed_slow(mario, luigi, target, 100);

                        bros_undim_background();
                        hero_hide_button(luigi);
                        battle_word_show(WORD_MISS, luigi, 0, -40);
                    }
                }
            }
        }
    }

    /* a good press: Mario goes on to the next round */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = knockback_adv_shoot_again;
        self->state(self);
        return;
    }

    /* a missed press: Luigi loses his hammer */
    if (mario->timing >> 12 == TIMING_MISSED && mario->timing >> 12 != oldMode &&
        mario->progress < pressEnd && IN_PLAY(luigi))
    {
        sprite_set_action(luigi, LUIGI_KNOCKBACK_LOSE_HAMMER, SPRITE_LUIGI_KNOCKBACK, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* Mario has arrived: the target drops, and it is defeated when it has no hp */
    if (mario->arrived)
    {
        play_sound(SE_FLOURISH, -1);
        target->part->staysUp = 0;
        if (target->part->hp == 0)
            enemy_defeat(target);

        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        luigi->path_start(47);
        self->state = knockback_adv_drop_return;
    }
}

static void knockback_adv_drop_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* The next round of the advanced form starts: the press times are set, and Luigi swings the bat. */
static void knockback_adv_shoot_again(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 round = mario->timing & 0xFFF;

    /* the first four rounds have fixed press times */
    if (round < 4)
    {
        mario->dy = gKnockbackKickFirst[round * 2];
        mario->dh = gKnockbackKickFirst[(mario->timing & 0xFFF) * 2 + 1];
    }
    else
    {
        const s8 *bounds = gKnockbackKickRange;

        if (bounds[0] < bounds[2])
            mario->dy = bounds[0] + rand_below(bounds[2] - bounds[0], mt19937_next());
        else
            mario->dy = bounds[2] + rand_below(bounds[0] - bounds[2], mt19937_next());

        if (bounds[1] < bounds[3])
            mario->dh = bounds[1] + rand_below(bounds[3] - bounds[1], mt19937_next());
        else
            mario->dh = bounds[3] + rand_below(bounds[1] - bounds[3], mt19937_next());
    }

    /* the hit sparks, and Luigi swings the bat */
    effect_spawn_at(EFFECT_HIT_BRO, mario->pos.x / ONE_PIXEL - 4, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL, mario);
    HERO_PLAY(luigi, LUIGI_KNOCKBACK_BAT, SPRITE_LUIGI_KNOCKBACK, ANIM_HOLD_LAST);
    luigi->path_start(4);
    luigi->timing &= 0xFFF;
    self->state = knockback_adv_shoot_wait;
}

static void knockback_adv_shoot_wait(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);
    path_step(mario);

    if (luigi->arrived)
    {
        HERO_GO_TO(mario, target->aim_x() - 10, target->aim_y() + 3, target->aim_z() - 21, Q8(6.0));
        HERO_PLAY(mario, MARIO_KNOCKBACK_SHOOT, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        mario->timing &= 0xFFF;
        self->state = knockback_adv_fly_again;
    }
}

/* Mario flies at the target again: a press of A in time makes him kick off, otherwise he rolls on. */
static void knockback_adv_fly_again(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -12;
    s32 pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the A button shows for Mario */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    /* a good press: Mario kicks off the target */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = knockback_adv_kick;
        self->state(self);
        return;
    }

    /* the flight picture has ended: Mario rolls on */
    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        mario->timing &= 0xFFF;
        self->state = knockback_adv_fly_on_again;
    }
}

/* Mario flies on to the target in the advanced form. A press in time still makes him kick off. */
static void knockback_adv_fly_on_again(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -12;
    s32 pressStart = mario->dy * perFrame + pressEnd;
    pressEnd += mario->dh * perFrame;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* in the window the A button shows for Mario */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 20, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 20, -20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }
    }

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 20, -20);
                }
            }
        }
    }

    /* a good press: Mario kicks off the target */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = knockback_adv_kick;
        self->state(self);
        return;
    }

    /* Mario has arrived: his hit lands on the target */
    if (mario->arrived)
    {
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_LUIGI | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(KNOCKBACK_HIT_ADV_FLY) |
                           HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT_3, target->aim_x() + 4, target->aim_y(), 24, target);
        }

        self->state = knockback_adv_finish;
    }
}

/* ==========================================================================
 * Advanced form: the finish
 * ========================================================================== */

static void knockback_adv_finish(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    target->part->staysUp = 0;
    if (target->part->hp == 0)
        enemy_defeat(target);

    HERO_PLAY(mario, MARIO_KNOCKBACK_TUCK, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
    self->state = knockback_adv_finish_recoil;
}

static void knockback_adv_finish_recoil(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_KNOCKBACK_ROLL, SPRITE_MARIO_KNOCKBACK, ANIM_LOOP);
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL + 9, mario->part->homeY / ONE_PIXEL + 16,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 32, Q8(4.0));
        self->state = knockback_adv_finish_land;
    }
}

static void knockback_adv_finish_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_KNOCKBACK_LAND, SPRITE_MARIO_KNOCKBACK, ANIM_HOLD_LAST);
        self->state = knockback_adv_finish_return;
    }
}

static void knockback_adv_finish_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}
