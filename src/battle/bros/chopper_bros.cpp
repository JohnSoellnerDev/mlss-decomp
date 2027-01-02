/* Chopper Bros. (gMarioBrosAttacks[3]): Mario hammers Luigi into the ground (A), jumps, and Luigi pops up
 * under him (B) and whirls him over the target. In the advanced form Luigi goes on under the enemy and
 * throws it up for Mario's hammer. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/bros/chopper_bros.h"
#include "struct/sound_ids.h"
#include "system/interwork_glue.h"
#include "math/mt19937.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "battle/battle_draw.h"

enum DashWork
{
    DASH_PRESSES = 2,
    DASH_UNTIL /* progress after which presses no longer count */
};

#define EFFECT_DIRT 0x5DF /* where somebody comes out of the ground */

s8 gChopperDelayFirst[][2] = {
#include "data/battle/bros/chopper_bros/gChopperDelayFirst.inc"
};

s8 gChopperDelayRange[] = {
#include "data/battle/bros/chopper_bros/gChopperDelayRange.inc"
};

s8 gChopperWindowFirst[][2] = {
#include "data/battle/bros/chopper_bros/gChopperWindowFirst.inc"
};

s8 gChopperWindowRange[] = {
#include "data/battle/bros/chopper_bros/gChopperWindowRange.inc"
};

u8 gChopperMaxRounds[] = {
#include "data/battle/bros/chopper_bros/gChopperMaxRounds.inc"
};

static void chopper_bros_line_up(Actor *self);
static void chopper_bros_mario_arrive(Actor *self);
static void chopper_bros_wait_luigi(Actor *self);
static void chopper_bros_get_ready(Actor *self);
static void chopper_bros_raise_hammer(Actor *self);
static void chopper_bros_hammer_luigi(Actor *self);
static void chopper_bros_missed_start(Actor *self);

static void chopper_bros_missed_dash(Actor *self);
static void chopper_bros_missed_hit(Actor *self);
static void chopper_bros_missed_recoil(Actor *self);
static void chopper_bros_missed_land(Actor *self);
static void chopper_bros_missed_return(Actor *self);
static void chopper_bros_bury_luigi(Actor *self);
static void chopper_bros_wait_buried(Actor *self);
static void chopper_bros_jump(Actor *self);

static void chopper_bros_fly(Actor *self);
static void chopper_bros_weak_swing(Actor *self);
static void chopper_bros_weak_hit(Actor *self);
static void chopper_bros_weak_recoil(Actor *self);
static void chopper_bros_weak_return(Actor *self);
static void chopper_bros_luigi_dig_out(Actor *self);
static void chopper_bros_luigi_hop(Actor *self);
static void chopper_bros_luigi_return(Actor *self);

static void chopper_bros_lift_off(Actor *self);
static void chopper_bros_rise(Actor *self);
static void chopper_bros_short_fall(Actor *self);
static void chopper_bros_short_land(Actor *self);
static void chopper_bros_short_return(Actor *self);
static void chopper_bros_luigi_pop_out(Actor *self);
static void chopper_bros_luigi_hop_off(Actor *self);
static void chopper_bros_luigi_land(Actor *self);

static void chopper_adv_start(Actor *self);
static void chopper_adv_send_luigi(Actor *self);
static void chopper_adv_burrow(Actor *self);
static void chopper_adv_weak_hit(Actor *self);
static void chopper_adv_weak_recoil(Actor *self);
static void chopper_adv_weak_land(Actor *self);
static void chopper_adv_weak_return(Actor *self);

static void chopper_adv_luigi_look_out(Actor *self);
static void chopper_adv_luigi_leave(Actor *self);
static void chopper_adv_luigi_come_home(Actor *self);
static void chopper_bros_whirl_start(Actor *self);
static void chopper_bros_whirl_down(Actor *self);
static void chopper_bros_whirl(Actor *self);
static void chopper_bros_whirl_land(Actor *self);
static void chopper_bros_whirl_return(Actor *self);

static void chopper_adv_pop_up(Actor *self);
static void chopper_adv_push(Actor *self);
static void chopper_adv_luigi_jump(Actor *self);
static void chopper_adv_hammer_luigi(Actor *self);
static void chopper_adv_stop(Actor *self);
static void chopper_adv_stop_land(Actor *self);
static void chopper_adv_stop_return(Actor *self);

static void chopper_adv_target_launch(Actor *self);
static void chopper_adv_target_fly(Actor *self);
static void chopper_adv_target_land(Actor *self);
static void chopper_adv_luigi_stop(Actor *self);
static void chopper_adv_luigi_walk_off(Actor *self);
static void chopper_adv_bury_luigi(Actor *self);
static void chopper_adv_sink(Actor *self);
static void chopper_adv_pick_delay(Actor *self);

static void chopper_adv_wait_fall(Actor *self);
static void chopper_adv_wait_press(Actor *self);
static void chopper_adv_slip(Actor *self);
static void chopper_adv_slip_catch(Actor *self);
static void chopper_adv_slip_carry(Actor *self);
static void chopper_adv_slip_jump_off(Actor *self);
static void chopper_adv_slip_dig_out(Actor *self);

static void chopper_adv_pop_up_again(Actor *self);
static void chopper_adv_push_again(Actor *self);
static void chopper_adv_luigi_jump_again(Actor *self);
static void chopper_adv_hammer_again(Actor *self);
static void chopper_adv_mario_return(Actor *self);
static void chopper_adv_finish(Actor *self);

/* The first state of the attack */
bool chopper_bros_start(Actor *self)
{
    BroStats *stats = hero_stats(self);
    Actor *mario;
    Actor *luigi;

    self->part->damageScale = stats->jumpScale;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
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
    self->state = chopper_bros_line_up;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

/* ==========================================================================
 * The bros line up for the attack
 * ========================================================================== */

static void chopper_bros_line_up(Actor *self)
{
    Actor *mario;
    Actor *luigi;

    gWorld->brosMove = BROS_CHOPPER;
    gWorld->advance =
        (gParty->bros[PARTY_MARIO].hintHammer & 1) + (gParty->bros[PARTY_MARIO].advancedHammer & 1) * 2;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    HERO_GO_TO(luigi, luigi->part->homeX / ONE_PIXEL + 20, luigi->part->homeY / ONE_PIXEL - 16,
               luigi->part->homeZ / ONE_PIXEL, Q8(2.0));
    HERO_WALK(luigi);
    luigi->walk_to_end();

    HERO_GO_TO(mario, mario->part->homeX / ONE_PIXEL - 20, mario->part->homeY / ONE_PIXEL + 16,
               mario->part->homeZ / ONE_PIXEL, Q8(2.0));
    HERO_WALK(mario);
    self->state = chopper_bros_mario_arrive;
}

static void chopper_bros_mario_arrive(Actor *self)
{
    Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);

    if (mario->arrived)
    {
        HERO_STAND_STILL(mario);
        self->state = chopper_bros_wait_luigi;
    }
}

static void chopper_bros_wait_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == 0)
    {
        mario->path_start(16);
        self->state = chopper_bros_get_ready;
    }
}

static void chopper_bros_get_ready(Actor *self)
{
    Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
        self->state = chopper_bros_raise_hammer;
    }
}

static void chopper_bros_raise_hammer(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, ANIM_LOOP);
        mario->path_start(20);
        mario->timing &= 0xFFF;
        self->state = chopper_bros_hammer_luigi;
    }
}

/* ==========================================================================
 * The hammer blow on Luigi, and the miss
 * ========================================================================== */

/* Mario brings his hammer down on Luigi. A in time buries him in the ground; a miss only knocks him over. */
static void chopper_bros_hammer_luigi(Actor *self)
{
    Actor *luigi;
    Actor *target;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    s32 pressStart = 0;
    s32 pressEnd = PATH_END;
    path_advance_flagged(mario);

    /* the blow is not done before the end of Mario's way */
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    /* the press is still open: nothing is decided yet */
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* before the window the picture slows down and the background dims */
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the A button shows in the window */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, 0, BUTTON_TAP);

            /* A in time: Mario's blow counts */
            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_OK, mario, 22, 0);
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
        /* the window is over: no A in time is a miss */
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
            /* a press of B, or of A that did not count, is a miss */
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

    s32 result = mario->timing >> 12;

    /* a hit in the window: Luigi is buried under the hammer */
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = chopper_bros_bury_luigi;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    /* no hit: the hammer comes down on Luigi, who is knocked flat */
    play_sound(SE_HAMMER_WEAK_HIT, -1);
    HERO_PLAY(mario, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_CHOPPER_KNOCKED_FLAT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);

    effect_spawn_at(EFFECT_NONE, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL, mario->pos.z / ONE_PIXEL,
                    luigi);
    self->state = chopper_bros_missed_start;
}

/* Mario only knocks Luigi over, who tumbles into the target. */
static void chopper_bros_missed_start(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(mario, MARIO_CHOPPER_DROP_HANDLE, SPRITE_MARIO_CHOPPER, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, LUIGI_CHOPPER_GET_UP, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
        self->state = chopper_bros_missed_dash;
    }
}

static void chopper_bros_missed_dash(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        effect_spawn_at(EFFECT_NONE, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        HERO_PLAY(luigi, LUIGI_CHOPPER_HOP, SPRITE_LUIGI_CHOPPER, ANIM_LOOP);

        HERO_GO_TO(luigi, target->aim_x() - 8, target->aim_y(), 8, Q8(2.0));
        self->state = chopper_bros_missed_hit;
    }
}

static void chopper_bros_missed_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_HIT, -1);
        luigi->statusArg = 0;
        luigi->statusExtra = Q8(1.0);
        bro_attack_hit(luigi, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(CHOPPER_HIT_MISSED) |
                           HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        luigi->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT, target->aim_x(), target->aim_y(), 20, target);
        }

        HERO_PLAY(luigi, LUIGI_CHOPPER_DASH, SPRITE_LUIGI_CHOPPER, ANIM_LOOP);
        self->state = chopper_bros_missed_recoil;
    }
}

static void chopper_bros_missed_recoil(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_JUMP_TO(luigi, luigi->aim_x() - 12, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 4, Q8(5.0));
        HERO_PLAY(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, ANIM_HOLD_LAST);
        self->state = chopper_bros_missed_land;
    }
}

static void chopper_bros_missed_land(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        self->state = chopper_bros_missed_return;
    }
}

static void chopper_bros_missed_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void chopper_bros_bury_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY(mario, HAMMER_STRIKE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_CHOPPER_POUNDED_IN, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
    effect_spawn_at(EFFECT_HIT_BRO, mario->pos.x / ONE_PIXEL + 24, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL + 24, luigi);
    self->state = chopper_bros_wait_buried;
}

static void chopper_bros_wait_buried(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, HAMMER_LEAN, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
        self->state = chopper_bros_jump;
    }
}

/* ==========================================================================
 * The jump, the flight and the weak swing
 * ========================================================================== */

static void chopper_bros_jump(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_PLAY(luigi, LUIGI_CHOPPER_IN_GROUND, SPRITE_LUIGI_CHOPPER, ANIM_LOOP);
        HERO_JUMP_TO(mario, target->aim_x() - 24, target->aim_y(), 0, 40, Q8(3.6));

        HERO_PLAY(mario, HAMMER_WAIT, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
        mario->timing &= 0xFFF;
        self->state = chopper_bros_fly;
    }
}

/* Mario flies up with Luigi; B in time lifts them off, and A in time starts the advanced form. */
static void chopper_bros_fly(Actor *self)
{
    s32 pressEnd;
    s32 pathEnd;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    pressEnd = PATH_END;
    pathEnd = PATH_END;
    path_step(mario);
    luigi->pos.x = mario->pos.x;
    luigi->pos.y = mario->pos.y;

    /* B counts from 14 steps before the end of the way to 8 after it; the slow motion starts 20 before */
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressEnd + perFrame * -20;
    s32 pressStart = pressEnd + perFrame * -14;
    pressEnd += perFrame * 8;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* the picture slows down and the background dims */
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with
         * the advanced one */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else
             * only a glimpse */
            if (gWorld->advance == ADVANCE_KNOWN)
                hero_show_button(mario, A_BUTTON, -24, 0, BUTTON_TAP);
            else if (gWorld->advance == ADVANCE_HINT)
                hero_show_button(mario, BUTTON_IF_LEARNED, -24, 0, BUTTON_TAP);

            /* A in time with the advanced form known or hinted: the word ADVANCE shows */
            if (gWorld->advance != ADVANCE_NONE && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
            {
                battle_word_show(WORD_ADVANCE, mario, -36, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                mario->timing &= 0xFFF;
                mario->timing |= TIMING_ADVANCED << 12;
            }
            else if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 46, -8);
                hero_hide_button(luigi);
                hero_hide_button(mario);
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
            /* A miss in such a window */
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
                hero_hide_button(mario);
            }
            else if (mario->progress <= pressEnd &&
                     (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    hero_hide_button(mario);
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, -8);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    /* in the window after the end of the way: B lifts off, A goes on to the advanced form */
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        if (result == TIMING_HIT)
        {
            mario->timing &= 0xFFF;
            self->state = chopper_bros_lift_off;
            self->state(self);
            return;
        }

        if (result == TIMING_ADVANCED)
        {
            mario->timing &= 0xFFF;
            self->state = chopper_adv_start;
            self->state(self);
            return;
        }
    }

    /* no press: Mario takes the low rising pose and holds it */
    if (mario->step_reached(PATH_END) && IN_PLAY(mario))
    {
        sprite_set_action(mario, MARIO_CHOPPER_RISE_LOW, SPRITE_MARIO_CHOPPER, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (!mario->arrived)
        return;

    /* no hit: Mario raises the hammer and walks to his spot; Luigi looks out */
    play_sound(SE_SOFT_LANDING, -1);
    HERO_PLAY(mario, HAMMER_RAISE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    HERO_PLAY(luigi, LUIGI_CHOPPER_LOOK_OUT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);

    HERO_GO_TO(mario, mario->aim_x(), mario->aim_y(), 16, Q8(1.0));
    mario->motionStart = DIV(PATH_END, 4);
    self->state = chopper_bros_weak_swing;
}

static void chopper_bros_weak_swing(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_SWING, -1);
        HERO_PLAY(mario, MARIO_HAMMER_BOUNCE, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, LUIGI_CHOPPER_LAUGH, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);

        effect_spawn_at(EFFECT_WEAK_HIT, luigi->pos.x / ONE_PIXEL + 28, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL + 24, luigi);
        mario->path_start(5);
        self->state = chopper_bros_weak_hit;
    }
}

static void chopper_bros_weak_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(CHOPPER_HIT_WEAK) |
                           HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_HIT_BRO, target->aim_x() - 20, target->aim_y(), 16, target);
        }

        self->state = chopper_bros_weak_recoil;
    }
}

static void chopper_bros_weak_recoil(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_JUMP_TO(mario, mario->aim_x() - 32, mario->aim_y(), 0, mario->baseZ / ONE_PIXEL + 4, Q8(5.0));
        HERO_ACT(mario, HERO_JUMP);
        self->state = chopper_bros_weak_return;
    }
}

static void chopper_bros_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (mario->arrived)
    {
        if (IN_PLAY(luigi))
            luigi->state = chopper_bros_luigi_dig_out;

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void chopper_bros_luigi_dig_out(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_DIG, -1);
    HERO_PLAY(luigi, LUIGI_CHOPPER_CLIMB_OUT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    self->state = chopper_bros_luigi_hop;
}

static void chopper_bros_luigi_hop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_ACT(luigi, HERO_JUMP);
        luigi->sprite->flipX = 1;
        HERO_JUMP_TO(luigi, luigi->aim_x() - 24, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 32, Q8(6.0));
        self->state = chopper_bros_luigi_return;
    }
}

static void chopper_bros_luigi_return(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void chopper_bros_lift_off(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (IN_PLAY(luigi))
        luigi->state = chopper_bros_luigi_pop_out;

    play_sound(SE_LIFT_OFF, -1);
    HERO_PLAY(mario, MARIO_CHOPPER_SWING_DOWN, SPRITE_MARIO_CHOPPER, ANIM_LOOP);

    if (IN_PLAY(mario))
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL, mario->baseY / ONE_PIXEL,
                     target->baseZ / ONE_PIXEL + target->ofsZ + 6, -1);
        mario->jump_over(target, 48);
        path_set_jump_speed(mario, Q8(3.0));
    }

    mario->timing &= 0xFFF;
    self->state = chopper_bros_rise;
}

/* ==========================================================================
 * The rise and the short fall
 * ========================================================================== */

/* A at the top keeps Mario in the air for the whirl. */
static void chopper_bros_rise(Actor *self)
{
    s32 slowStart;
    s32 pressStart;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    slowStart = PATH_END;
    pressStart = PATH_END;

    /* the window: A counts from 12 steps before the end of the way; the slow motion starts 18 before */
    path_step(mario);
    s16 perFrame = mario->motionStart;
    slowStart += perFrame * -18;
    pressStart += perFrame * -12;
    s32 goOnFrom = pressStart;
    u16 pressEnd = PATH_END;
    u16 landing = PATH_END;

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* the picture slows down and the background dims */
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            /* in the window the A button shows; one press in time is enough */
            hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_MASH);

            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) != 0)
            {
                battle_word_show(WORD_GREAT, mario, -8, -36);
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_HIT << 12;
            }
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            /* no press before the landing: a miss */
            if (mario->step_reached(landing))
            {
                gWorld->pressDone |= A_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
                body_speed_slow(mario, luigi, target, 100);
                bros_undim_background();
                hero_hide_button(mario);
            }
            else if (mario->progress <= landing)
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
                        battle_word_show(WORD_MISS, mario, -8, -36);
                    }
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    /* a hit in time: Mario goes on to the whirl */
    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, landing) && result == TIMING_HIT)
    {
        if (IN_PLAY(mario))
            mario->state = chopper_bros_whirl_start;

        return;
    }

    /* Mario starts the rising pose; it loops */
    if (mario->step_reached(slowStart) && IN_PLAY(mario))
    {
        sprite_set_action(mario, MARIO_CHOPPER_RISE, SPRITE_MARIO_CHOPPER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!mario->arrived)
        return;

    /* the rise ends: Mario moves to his aim point, then falls */
    play_sound(SE_LANDING, -1);
    HERO_PLAY(mario, MARIO_CHOPPER_FLY, SPRITE_MARIO_CHOPPER, ANIM_LOOP);

    if (IN_PLAY(mario))
    {
        path_set_end(mario, mario->aim_x(), mario->aim_y(), 0, -1);
        path_set_accel(mario, 0, Q8(0.4));
    }

    self->state = chopper_bros_short_fall;
}

/* One hit, when Mario passes the top of the target */
static void chopper_bros_short_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;
    s32 hitZ;

    path_accel_step(mario);

    /* the hit height: 4 pixels below the top of the target */
    hitZ = target->baseZ + target->ofsZ * ONE_PIXEL - 4 * ONE_PIXEL;

    /* the hit happens in the frame in which Mario passes that height */
    if ((mario->pos.z - hitZ) * (mario->baseZ - hitZ) < 0)
    {
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(CHOPPER_HIT_FALL) |
                           HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_WEAK_HIT, target->aim_x(), target->aim_y(), 20, target);
        }
    }

    /* Mario has arrived: he lands flat, with a sound and the landing effect */
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL + 2,
                        mario->pos.z / ONE_PIXEL, mario);
        HERO_PLAY(mario, MARIO_CHOPPER_FALL_FLAT, SPRITE_MARIO_CHOPPER, ANIM_LOOP);
        self->state = chopper_bros_short_land;
    }
}

static void chopper_bros_short_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, MARIO_CHOPPER_GET_UP, SPRITE_MARIO_CHOPPER, ANIM_LOOP);
        self->state = chopper_bros_short_return;
    }
}

static void chopper_bros_short_return(Actor *self)
{
    Actor *mario;
    Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void chopper_bros_luigi_pop_out(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_LIFT_OFF, -1);
    effect_spawn_at(EFFECT_DIRT, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL, luigi->pos.z / ONE_PIXEL,
                    luigi);
    HERO_PLAY(luigi, LUIGI_CHOPPER_SPIN_OUT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    self->state = chopper_bros_luigi_hop_off;
}

static void chopper_bros_luigi_hop_off(Actor *self)
{
    Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_JUMP_TO(luigi, luigi->aim_x() - 32, luigi->aim_y(), 0, 24, Q8(4.0));

        if (IN_PLAY(luigi))
        {
            luigi->state = chopper_bros_luigi_land;
            hero_jump(luigi);
        }
    }
}

static void chopper_bros_luigi_land(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    play_sound(SE_FALL_FLAT, -1);
    effect_spawn_at(EFFECT_LANDING, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                    luigi->pos.z / ONE_PIXEL, luigi);
    luigi->state = NULL;
}

/* ==========================================================================
 * Advanced form: Luigi goes under the enemy
 * ========================================================================== */

static void chopper_adv_start(Actor *self)
{
    Actor *mario;

    gWorld->advance = ADVANCE_RUNNING;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    HERO_JUMP_TO(mario, mario->aim_x(), mario->aim_y(), 23, 24, Q8(3.0));
    self->state = chopper_adv_send_luigi;
}

static void chopper_adv_send_luigi(Actor *self)
{
    Actor *mario;
    Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    path_step(mario);

    if (mario->arrived)
    {
        HERO_PLAY(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, ANIM_LOOP);
        HERO_GO_TO(luigi, target->aim_x() + 24, target->aim_y(), 0, Q8(1.4));
        luigi->timing &= 0xFFF;
        self->state = chopper_adv_burrow;
    }
}

/* Luigi on his way: B when he is under the target. Too late, and he passes below it while Mario strikes it
 * once. */
static void chopper_adv_burrow(Actor *self)
{
    Actor *target;
    s32 pressEnd;
    s32 pressStart;
    s32 goOnFrom;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    target = self->target;
    pressEnd = PATH_END;
    path_step(luigi);

    /* B counts from 26 steps before the end of the way to 14 before it; the slow motion starts 30 before */
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressEnd + perFrame * -30;
    goOnFrom = pressStart = pressEnd + perFrame * -26;
    pressEnd += perFrame * -14;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 25);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* Luigi's B button shows in the window */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* B in time: Luigi goes on to pop up under the target */
            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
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

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            /* no B by the end of the window: a miss */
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
                    }
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    /* a hit: Luigi pops up under the target */
    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = chopper_adv_pop_up;
        self->state(self);
        return;
    }

    if (luigi->arrived)
    {
        /* no hit: Luigi hops out, and Mario swings the hammer */
        play_sound(SE_DIG, -1);
        HERO_PLAY(luigi, LUIGI_CHOPPER_HOP_OUT, SPRITE_LUIGI_CHOPPER, ANIM_LOOP);
        luigi->drawGroup = 0;
        luigi->drawDepth = 0;

        if (IN_PLAY(luigi))
            luigi->state = chopper_adv_luigi_look_out;

        play_sound(SE_SWING, -1);
        HERO_PLAY(mario, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, ANIM_LOOP);
        mario->path_start(5);
        self->state = chopper_adv_weak_hit;
    }
}

/* Mario's hammer hits the target once Luigi has hopped out, with a weak blow. */
static void chopper_adv_weak_hit(Actor *self)
{
    Actor *mario;
    Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    path_advance_flagged(mario);

    if (mario->arrived)
    {
        play_sound(SE_HAMMER_WEAK_HIT, -1);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(CHOPPER_HIT_ADV_WEAK) |
                           HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        /* the hit effect shows only if the target is still standing */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(0, target->aim_x(), target->aim_y(), 0, target);
        }

        self->state = chopper_adv_weak_recoil;
    }
}

static void chopper_adv_weak_recoil(Actor *self)
{
    Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone) /* animation done */
    {
        HERO_JUMP_TO(mario, mario->aim_x() - 32, mario->aim_y(), 0, mario->baseZ / ONE_PIXEL + 2, Q8(3.0));
        HERO_ACT(mario, HERO_FALL);
        self->state = chopper_adv_weak_land;
    }
}

static void chopper_adv_weak_land(Actor *self)
{
    Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT(mario, HERO_LAND);
        self->state = chopper_adv_weak_return;
    }
}

static void chopper_adv_weak_return(Actor *self)
{
    Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void chopper_adv_luigi_look_out(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_PLAY(luigi, LUIGI_CHOPPER_LOOK_ROUND, SPRITE_LUIGI_CHOPPER, ANIM_LOOP);
        self->state = chopper_adv_luigi_leave;
    }
}

/* Out of the picture on the right, to come home from the left */
static void chopper_adv_luigi_leave(Actor *self)
{
    Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->sprite->animDone)
    {
        if (IN_PLAY(luigi))
        {
            luigi->set_end_on_screen(272, luigi->baseY / ONE_PIXEL, 0);
            path_set_speed(luigi, Q8(4.0));
        }

        HERO_WALK(luigi);
        self->state = chopper_adv_luigi_come_home;
    }
}

static void chopper_adv_luigi_come_home(Actor *self)
{
    Actor *luigi;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    path_step(luigi);

    if (luigi->arrived)
    {
        luigi->pos.x -= 304 * ONE_PIXEL;
        luigi->baseX = luigi->pos.x;
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* ==========================================================================
 * The whirl that carries Luigi over the target
 * ========================================================================== */

/* Mario's first hit of the whirl: the target stays up, and the A button shows for more hits. */
static void chopper_bros_whirl_start(Actor *self)
{
    Actor *mario;
    Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    target->part->staysUp = 1;

    /* the hit is counted like a hammer blow */
    mario->statusArg = 0;
    mario->statusExtra = Q8(1.0);
    bro_attack_hit(mario, target, 0, 0,
                   HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(CHOPPER_HIT_WHIRL) | HIT_AS_HAMMER |
                       HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
    mario->pos.count++;

    if (target->part->hp > 0 || target->part->staysUp)
    {
        effect_spawn_at(EFFECT_WHIRL_HIT, target->aim_x(), target->aim_y(), 16, target);
    }

    /* a pause may last this long; the presses are counted from zero */
    mario->work[DASH_UNTIL] = mario->progress + 10 * PATH_END;
    mario->work[DASH_PRESSES] = 0;
    HERO_PLAY(mario, MARIO_CHOPPER_WHIRL, SPRITE_MARIO_CHOPPER, ANIM_LOOP);
    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);
    self->state = chopper_bros_whirl_down;
}

static void chopper_bros_whirl_down(Actor *self)
{
    Actor *mario;
    Actor *target;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    target = self->target;
    HERO_GO_TO(mario, mario->baseX / ONE_PIXEL, mario->baseY / ONE_PIXEL, target->baseZ / ONE_PIXEL, Q8(4.0));
    mario->path_start(50);
    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);
    self->state = chopper_bros_whirl;
}

/* Every press of A is another hit; while the player's help slows things down it takes three. The whirl lasts
 * 50 frames at full speed: the limit for a pause (dash.until) is ten times as long and never reached. */
static void chopper_bros_whirl(Actor *self)
{
    Actor *luigi;
    Actor *target;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);
    hero_show_button(mario, A_BUTTON, 24, 4, BUTTON_TAP);

    if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
        mario->work[DASH_PRESSES]++;

    /* at full speed one press is a hit; while slowed, three presses are needed */
    if ((mario->motionSpeed == Q8(1.0) && mario->work[DASH_PRESSES] > 0) || mario->work[DASH_PRESSES] > 2)
    {
        battle_word_show(WORD_GREAT, mario, -8, -36);
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, target, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(CHOPPER_HIT_WHIRL) |
                           HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 x = target->aim_x();
            s32 y = target->aim_y();

            effect_spawn_at(EFFECT_WHIRL_HIT, x, y, 16, target);
        }

        mario->work[DASH_UNTIL] = mario->progress + 10 * PATH_END;
        mario->work[DASH_PRESSES] = 0;
    }

    /* the whirl ends when its time runs out */
    if (mario->work[DASH_UNTIL] < mario->progress)
        mario->arrived = 1;
    if (!mario->arrived)
        return;

    /* the whirl ends: normal speed again, and the target comes down */
    play_sound(SE_WIND_UP, -1);
    body_speed_slow(mario, luigi, target, 100);
    bros_undim_background();
    hero_hide_button(mario);
    target->part->staysUp = 0;

    /* a target with no hp left is defeated */
    if (target->part->hp == 0)
        enemy_defeat(target);

    /* Luigi walks home */
    HERO_GO_HOME(luigi, Q8(4.0));
    HERO_WALK(luigi);
    luigi->walk_to_end();

    /* Mario walks home on the ground, or falls from the air */
    if (mario->pos.z == 0)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
    else
    {
        if (IN_PLAY(mario))
        {
            path_set_end(mario, mario->aim_x(), mario->aim_y(), 0, -1);
            path_set_accel(mario, 0, Q8(0.4));
        }

        HERO_ACT(mario, HERO_FALL);
        self->state = chopper_bros_whirl_land;
    }
}

static void chopper_bros_whirl_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT(mario, HERO_LAND);
        self->state = chopper_bros_whirl_return;
    }
}

static void chopper_bros_whirl_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

/* ==========================================================================
 * Advanced form: the push and the hammer
 * ========================================================================== */

static void chopper_adv_pop_up(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    target->part->staysUp = 1;
    target->work[PARTNER_JOINED] = 1;
    if (target->baseZ == 0 && IN_PLAY(target))
        target->state = chopper_adv_target_launch;

    effect_spawn_at(EFFECT_DIRT, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL, luigi->pos.z / ONE_PIXEL,
                    luigi);
    HERO_PLAY(luigi, LUIGI_CHOPPER_POP_UP, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    luigi->path_start(8);
    self->state = chopper_adv_push;
}

/* The target flies up as soon as Luigi's head reaches it. */
static void chopper_adv_push(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(luigi);

    if (target->work[PARTNER_JOINED] != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        IN_PLAY(target))
    {
        target->state = chopper_adv_target_launch;
    }

    if (luigi->arrived)
    {
        HERO_JUMP_TO(luigi, target->aim_x(), target->aim_y(), 0, 32, Q8(6.0));
        HERO_ACT(luigi, HERO_JUMP);
        self->state = chopper_adv_luigi_jump;
    }
}

/* Luigi jumps up under the target; it flies up as soon as his head reaches it. */
static void chopper_adv_luigi_jump(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    /* at the top of his jump Luigi falls; a target he had joined is a miss */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)))
    {
        if (target->work[PARTNER_JOINED] != 0)
        {
            target->work[PARTNER_JOINED] = 0;
            battle_word_show(WORD_MISS, luigi, 46, 8);
            target->part->staysUp = 0;
        }

        HERO_ACT(luigi, HERO_FALL);
    }

    /* the target flies up once Luigi is above its base */
    if (target->work[PARTNER_JOINED] != 0 && target->baseZ < luigi->pos.z + luigi->ofsZ && IN_PLAY(target))
        target->state = chopper_adv_target_launch;

    /* Luigi stands still; Mario holds the hammer ready for the blow */
    if (luigi->arrived)
    {
        HERO_STAND_STILL(luigi);
        HERO_PLAY(mario, HAMMER_HOLD, SPRITE_MARIO_HAMMER, ANIM_LOOP);
        mario->path_start(10);
        mario->timing &= 0xFFF;
        self->state = chopper_adv_hammer_luigi;
    }
}

/* Mario's hammer comes down on Luigi in the advanced form. A in time buries him; otherwise Mario pounds. */
static void chopper_adv_hammer_luigi(Actor *self)
{
    Actor *luigi;
    Actor *target;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;
    path_advance_flagged(mario);

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 25);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 16);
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
        /* the window is over without A: a miss */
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
                    battle_word_show(WORD_MISS, mario, -42, 16);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    /* A in time: Mario goes on to bury Luigi */
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = chopper_adv_bury_luigi;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    /* no A: Luigi stops, and Mario pounds the ground */
    if (IN_PLAY(luigi))
        luigi->state = chopper_adv_luigi_stop;

    self = mario;
    HERO_PLAY(self, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    self->state = chopper_adv_stop;
}

static void chopper_adv_stop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        if (IN_PLAY(mario))
        {
            path_set_end(mario, mario->aim_x(), mario->aim_y(), 0, -1);
            path_set_accel(mario, 0, Q8(0.4));
        }

        HERO_ACT(mario, HERO_FALL);
        self->state = chopper_adv_stop_land;
    }
}

static void chopper_adv_stop_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_accel_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_ACT(mario, HERO_LAND);
        self->state = chopper_adv_stop_return;
    }
}

static void chopper_adv_stop_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

/* State of the enemy: hit from below it flies up and back to its place, with the whole enemy if it is a part
 * of one. Enemies that dodge hammers do not mind. */
static void chopper_adv_target_launch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    void (*next)(Actor *);

    if (self->part->tmpl->reaction & AVOIDS_HAMMER)
    {
        next = NULL;
    }
    else
    {
        Actor *owner;

        /* Luigi's GREAT shows, and the enemy is tossed up */
        battle_word_show(WORD_GREAT, luigi, 46, 8);
        owner = self;
        play_sound(SE_LAUNCH, -1);
        self->part->tossed = 1;

        /* the launch counts as a hit by Mario's hammer */
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);
        bro_attack_hit(mario, self, 0, 0,
                       HIT_MARIO | HIT_HAMMER | HIT_BROS_ATTACK | HIT_GRADE(CHOPPER_HIT_ADV_LAUNCH) |
                           HIT_PIERCES | HIT_POPUP_ON_GROUND);
        mario->pos.count++;

        /* the great-hit effect shows if the enemy is still there */
        if (self->part->hp > 0 || self->part->staysUp)
        {
            effect_spawn_at(EFFECT_GREAT_HIT_3, self->aim_x(), self->aim_y(), 22, self);
        }

        /* the enemy is no longer joined to Luigi */
        self->work[PARTNER_JOINED] = 0;

        if (self->part->link != NULL)
        {
            ActorPart *part;

            /* a part of a bigger enemy: the main part flies */
            self->state = NULL;
            part = self->part;
            while (!(part->tmpl->status & IS_MAIN_PART))
                part = part->link;

            self = &part->body;
            self->motionSpeed = owner->motionSpeed;
        }

        self->target = owner;
        HERO_JUMP_TO(self, self->part->homeX / ONE_PIXEL, self->part->homeY / ONE_PIXEL,
                     self->part->homeZ / ONE_PIXEL, self->part->homeZ / ONE_PIXEL + 96, Q8(6.0));
        next = chopper_adv_target_fly;
    }

    self->state = next;
}

static void chopper_adv_target_fly(Actor *self)
{
    Actor *target = self->target;

    path_step(self);

    if (self->arrived)
    {
        self->state = NULL;
        target->state = chopper_adv_target_land;
    }
}

/* State of the enemy: waits until Luigi is done with it. */
static void chopper_adv_target_land(Actor *self)
{
    if (self->work[PARTNER_JOINED] == 0)
    {
        self->part->staysUp = 0;

        if (self->part->hp == 0)
            enemy_defeat(self);
        else
            self->state = NULL;
    }
}

static void chopper_adv_luigi_stop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    HERO_PLAY(luigi, LUIGI_CHOPPER_FALL_FLAT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
    self->state = chopper_adv_luigi_walk_off;
}

static void chopper_adv_luigi_walk_off(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->baseX += 32 * ONE_PIXEL;
        luigi->pos.x = luigi->baseX;

        if (IN_PLAY(luigi))
        {
            luigi->set_end_on_screen(272, luigi->baseY / ONE_PIXEL, 0);
            path_set_speed(luigi, Q8(4.0));
        }

        HERO_WALK(luigi);
        if (IN_PLAY(luigi))
            luigi->state = chopper_adv_luigi_come_home;
    }
}

static void chopper_adv_bury_luigi(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    self->target->work[PARTNER_JOINED] = 1;
    effect_spawn_at(EFFECT_HIT_BRO, mario->pos.x / ONE_PIXEL + 28, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL + 16, mario);
    HERO_PLAY(mario, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER, ANIM_HOLD_LAST);
    mario->path_start(5);
    self->state = chopper_adv_sink;
}

static void chopper_adv_sink(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 remain;
    s32 newZ;

    path_advance_flagged(mario);

    remain = PATH_END - mario->progress;
    if (remain >= 0 && mario->pos.z != 0)
        newZ = DIV(mario->pos.z * remain, remain + mario->motionStart);
    else
        newZ = 0;

    mario->pos.z = newZ;

    if (mario->arrived)
    {
        play_sound(SE_HAMMER_HIT, -1);
        HERO_PLAY(luigi, LUIGI_CHOPPER_POUNDED_IN, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
        self->state = chopper_adv_pick_delay;
    }
}

/* ==========================================================================
 * Advanced form: rounds, the press window and the slip
 * ========================================================================== */

/* How long this round waits: fixed for the first four, random after */
static void chopper_adv_pick_delay(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    /* the delay is picked when Mario's animation is done */
    if (mario->sprite->animDone)
    {
        s16 round = mario->timing & 0xFFF;

        if (round >= 0 && round < 4)
        {
            mario->dy = gChopperDelayFirst[round][0];
            mario->dh = gChopperDelayFirst[mario->timing & 0xFFF][1];
        }
        else
        {
            /* later rounds: random values in the range, whichever bound is lower */
            const s8 *bounds = gChopperDelayRange;

            if (bounds[0] < bounds[2])
                mario->dy = bounds[0] + rand_below(bounds[2] - bounds[0], mt19937_next());
            else
                mario->dy = bounds[2] + rand_below(bounds[0] - bounds[2], mt19937_next());

            if (bounds[1] < bounds[3])
                mario->dh = bounds[1] + rand_below(bounds[3] - bounds[1], mt19937_next());
            else
                mario->dh = bounds[3] + rand_below(bounds[1] - bounds[3], mt19937_next());
        }

        /* the move is set up again from zero progress */
        if (IN_PLAY(mario))
        {
            mario->motionStart = mario->dy != 0 ? DIV(PATH_END, mario->dy) : PATH_END;
            mario->progress = 0;
            mario->arrived = 0;
        }

        self->state = chopper_adv_wait_fall;
    }
}

/* Until the target has come down far enough; a press here is too early. */
static void chopper_adv_wait_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if ((gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)) != 0 && IN_PLAY(self))
        self->state = chopper_adv_slip;

    if (target->state != NULL)
    {
        if (target->baseZ < target->pos.z)
            return;
        if (mario->dh < target->pos.z / ONE_PIXEL)
            return;
    }

    mario->timing &= 0xFFF;
    self->state = chopper_adv_wait_press;
}

/* Luigi waits under the target for a press of B: in time the target pops up again. */
static void chopper_adv_wait_press(Actor *self)
{
    Actor *luigi;
    Actor *target;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    s32 pressEnd = PATH_END;
    s32 pressStart = 0;
    path_advance_flagged(mario);

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressStart))
        {
            body_speed_slow(mario, luigi, target, 25);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the B button shows for Luigi in the window */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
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
            /* the window is over without B: a miss */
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
                    }
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    /* B in time: the target pops up again */
    if (result != TIMING_PENDING && mario->step_in_window(pressStart, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = chopper_adv_pop_up_again;
        self->state(self);
        return;
    }

    if (!mario->arrived)
        return;

    mario->path_start(1);
    self->state = chopper_adv_slip;
}

static void chopper_adv_slip(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        target->work[PARTNER_JOINED] = 0;
        play_sound(SE_HOP, -1);
        HERO_ACT(mario, HERO_JUMP);
        HERO_JUMP_TO(mario, mario->aim_x(), mario->aim_y(), 8, 24, Q8(4.0));

        mario->path_start(15);
        HERO_GO_TO(luigi, mario->aim_x(), mario->aim_y(), 0, Q8(4.0));
        luigi->path_start(12);
        self->state = chopper_adv_slip_catch;
    }
}

static void chopper_adv_slip_catch(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    ActorPart *data = self->part;

    path_step(mario);
    path_step(luigi);

    if (luigi->arrived)
    {
        HERO_PLAY(luigi, LUIGI_CHOPPER_LOOK_OUT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
        luigi->sprite->flipX = 1;
        self->state = chopper_adv_slip_carry;
    }
}

static void chopper_adv_slip_carry(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (mario->arrived)
    {
        HERO_PLAY(mario, MARIO_CHOPPER_CARRIED, SPRITE_MARIO_CHOPPER, ANIM_LOOP);
        HERO_PLAY(luigi, LUIGI_CHOPPER_CARRY, SPRITE_LUIGI_CHOPPER, ANIM_LOOP);
        luigi->sprite->flipX = 0;

        if (IN_PLAY(mario))
        {
            ActorPart *data;

            data = mario->part;
            path_set_end(mario, data->homeX / ONE_PIXEL + 16, data->homeY / ONE_PIXEL + 24,
                         data->homeZ / ONE_PIXEL + 8, -1);
            path_set_speed(mario, Q8(1.5));
        }

        self->state = chopper_adv_slip_jump_off;
    }
}

/* Mario jumps down from the target; Luigi, under him, jumps out of the ground. */
static void chopper_adv_slip_jump_off(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* Luigi moves along with Mario */
    path_step(mario);
    luigi->pos.x = mario->pos.x;
    luigi->pos.y = mario->pos.y;

    if (mario->arrived)
    {
        /* Mario jumps down to his home place */
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->part->homeZ / ONE_PIXEL + 32, Q8(5.0));

        if (IN_PLAY(mario))
        {
            mario->state = NULL;
            hero_jump(mario);
        }

        /* Luigi jumps out of the ground */
        self = luigi;
        play_sound(SE_DIG, -1);
        HERO_PLAY(self, LUIGI_CHOPPER_JUMP_OUT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);

        luigi->drawGroup = 0;
        luigi->drawDepth = 0;
        self->state = chopper_adv_slip_dig_out;
    }
}

static void chopper_adv_slip_dig_out(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, luigi->part->homeZ / ONE_PIXEL + 32, Q8(5.0));

        if (IN_PLAY(luigi))
        {
            luigi->state = NULL;
            hero_jump(luigi);
        }
    }
}

static void chopper_adv_pop_up_again(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    target->work[PARTNER_JOINED] = 1;
    if (target->baseZ == 0 && IN_PLAY(target))
        target->state = chopper_adv_target_launch;

    effect_spawn_at(EFFECT_DIRT, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL, luigi->pos.z / ONE_PIXEL,
                    luigi);
    HERO_PLAY(luigi, LUIGI_CHOPPER_POP_UP, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
    luigi->drawGroup = 0;
    luigi->drawDepth = 0;
    luigi->path_start(8);
    self->state = chopper_adv_push_again;
}

/* ==========================================================================
 * Advanced form: the next rounds and the end
 * ========================================================================== */

/* Picks the next window for Mario's hammer and ends the attack after the most rounds this Bros. level allows
 * (0: no end). */
static void chopper_adv_push_again(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 limit;

    path_advance_flagged(luigi);

    /* the target flies up once Luigi's head is past its base */
    if (target->work[PARTNER_JOINED] != 0 && (target->baseZ << 6) < luigi->ofsZ * luigi->progress &&
        IN_PLAY(target))
    {
        target->state = chopper_adv_target_launch;
    }

    if (!luigi->arrived)
        return;

    HERO_JUMP_TO(luigi, target->aim_x(), target->aim_y(), 0, 32, Q8(6.0));

    if (IN_PLAY(luigi))
    {
        s32 id = luigi->part->id;

        if (id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* Mario waits with the hammer raised */
    HERO_PLAY(mario, HAMMER_POSE_WAIT, SPRITE_MARIO_DODGE_HAMMER, ANIM_HOLD_LAST);

    s16 round = mario->timing & 0xFFF;

    /* the first three rounds have fixed windows; later rounds take random ones */
    if (round >= 0 && round < 3)
    {
        mario->dy = gChopperWindowFirst[round][0];
        mario->dh = gChopperWindowFirst[mario->timing & 0xFFF][1];
    }
    else
    {
        const s8 *bounds = gChopperWindowRange;

        if (bounds[0] < bounds[2])
            mario->dy = bounds[0] + rand_below(bounds[2] - bounds[0], mt19937_next());
        else
            mario->dy = bounds[2] + rand_below(bounds[0] - bounds[2], mt19937_next());

        if (bounds[1] < bounds[3])
            mario->dh = bounds[1] + rand_below(bounds[3] - bounds[1], mt19937_next());
        else
            mario->dh = bounds[3] + rand_below(bounds[1] - bounds[3], mt19937_next());
    }

    /* one more round is counted */
    mario->timing++;

    limit = gChopperMaxRounds[gWorld->brosLevel];

    /* the round limit of this level ends the attack */
    if (limit != 0 && limit <= (mario->timing & 0xFFF))
    {
        if (IN_PLAY(self))
            self->state = chopper_adv_finish;
    }
    else
    {
        self->state = chopper_adv_luigi_jump_again;
    }
}

/* Luigi jumps up again for the next round of the advanced attack. */
static void chopper_adv_luigi_jump_again(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    /* at the top of his jump Luigi falls; a target he had joined is a miss */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)))
    {
        if (target->work[PARTNER_JOINED] != 0)
        {
            target->work[PARTNER_JOINED] = 0;
            battle_word_show(WORD_MISS, luigi, 46, 8);
            target->part->staysUp = 0;
        }

        HERO_ACT(luigi, HERO_FALL);
    }

    if (target->work[PARTNER_JOINED] != 0 && target->baseZ < luigi->pos.z + luigi->ofsZ && IN_PLAY(target))
        target->state = chopper_adv_target_launch;

    /* a press of A or B now ends the attack */
    if ((gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)) != 0)
    {
        if (IN_PLAY(self))
            self->state = chopper_adv_finish;

        play_sound(SE_CHOPPER_FINISH, -1);
    }

    /* Luigi lands and stands still; Mario winds up for the next blow */
    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_STAND_STILL(luigi);
        mario->path_start(12);
        mario->timing &= 0xFFF;
        self->state = chopper_adv_hammer_again;
    }
}

/* Mario's hammer blow in one round of the advanced attack. A in time buries Luigi; otherwise Luigi falls
 * flat. */
static void chopper_adv_hammer_again(Actor *self)
{
    s32 pressStart;
    s32 goOnFrom;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    pressStart = PATH_END;
    s32 pressEnd = PATH_END;

    /* the window of this round; the slow motion starts 12 steps before the end of the way */
    path_advance_flagged(mario);
    s32 perFrame = mario->motionStart;
    s32 slowStart = pressStart + perFrame * -12;
    pressStart += perFrame * mario->dy;
    goOnFrom = pressStart;
    pressEnd += perFrame * mario->dh;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 25);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 0);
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
                    battle_word_show(WORD_MISS, mario, -42, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing &= 0xFFF;
        self->state = chopper_adv_bury_luigi;
        self->state(self);
        return;
    }

    /* from the start of the window Mario holds the hammer up */
    if (mario->step_reached(pressStart) && IN_PLAY(mario))
    {
        sprite_set_action(mario, HAMMER_POSE_UP, SPRITE_MARIO_DODGE_HAMMER, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (!mario->arrived)
        return;

    /* Luigi falls flat; the target is no longer joined */
    target->work[PARTNER_JOINED] = 0;
    HERO_PLAY(luigi, LUIGI_CHOPPER_FALL_FLAT, SPRITE_LUIGI_CHOPPER, ANIM_HOLD_LAST);
    if (IN_PLAY(luigi))
        luigi->state = chopper_adv_luigi_stop;

    /* Mario pounds the ground, then goes back */
    self = mario;
    HERO_PLAY(self, MARIO_HAMMER_POUND, SPRITE_MARIO_HAMMER, ANIM_HOLD_LAST);
    self->state = chopper_adv_mario_return;
}

static void chopper_adv_mario_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}

static void chopper_adv_finish(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        target->work[PARTNER_JOINED] = 0;
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();

        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}
