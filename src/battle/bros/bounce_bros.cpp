/* Bounce Bros. (gLuigiBrosAttacks[0]): Luigi jumps on Mario's head and from there on the target. In the
 * advanced form Mario joins him in the air, and each of them can take an enemy of his own. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/bros/bounce_bros.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void bounce_bros_line_up(Actor *self);
static void bounce_bros_luigi_arrive(Actor *self);
static void bounce_bros_wait_mario(Actor *self);
static void bounce_bros_get_ready(Actor *self);
static void bounce_bros_wind_up(Actor *self);
static void bounce_bros_jump(Actor *self);
static void bounce_bros_over_mario(Actor *self);

static void bounce_bros_weak_land(Actor *self);
static void bounce_bros_low_jump(Actor *self);
static void bounce_bros_low_fly(Actor *self);
static void bounce_bros_good_drop(Actor *self);
static void bounce_bros_good_land(Actor *self);
static void bounce_bros_high_jump(Actor *self);
static void bounce_bros_high_rise(Actor *self);
static void bounce_bros_high_fall(Actor *self);

static void bounce_bros_mario_wind_up(Actor *self);
static void bounce_bros_mario_jump(Actor *self);
static void bounce_bros_mario_join(Actor *self);
static void bounce_bros_joint_dive(Actor *self);
static void bounce_bros_joint_fall(Actor *self);
static void bounce_bros_joint_return(Actor *self);
static void bounce_adv_mario_jump(Actor *self);
static void bounce_adv_mario_join(Actor *self);

static void bounce_adv_land(Actor *self);
static void bounce_adv_joint_jump(Actor *self);
static void bounce_adv_joint_fly(Actor *self);
static void bounce_adv_joint_hit(Actor *self);
static void bounce_adv_split(Actor *self);
static void bounce_adv_luigi_fly(Actor *self);
static void bounce_adv_luigi_return(Actor *self);
static void bounce_adv_luigi_land(Actor *self);

static void bounce_adv_luigi_end(Actor *self);
static void bounce_adv_luigi_drop(Actor *self);
static void bounce_adv_mario_aim(Actor *self);
static void bounce_adv_mario_fly(Actor *self);
static void bounce_adv_mario_return(Actor *self);
static void bounce_adv_mario_land(Actor *self);
static void bounce_adv_mario_end(Actor *self);
static void bounce_adv_mario_drop(Actor *self);

/* ==========================================================================
 * The bounce attack: Luigi comes down on Mario
 * ========================================================================== */

/* The first state of the attack */
bool bounce_bros_start(Actor *self)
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
    self->state = bounce_bros_line_up;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void bounce_bros_line_up(Actor *self)
{
    gWorld->brosMove = BROS_BOUNCE;
    gWorld->advance =
        (gParty->bros[PARTY_LUIGI].hintJump & 1) + (gParty->bros[PARTY_LUIGI].advancedJump & 1) * 2;

    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    HERO_GO_TO(mario, mario->part->homeX / ONE_PIXEL + 8, mario->part->homeY / ONE_PIXEL + 16,
               mario->part->homeZ / ONE_PIXEL, Q8(3.0));
    HERO_WALK(mario);
    mario->walk_to_end();

    HERO_GO_TO(luigi, luigi->part->homeX / ONE_PIXEL - 20, luigi->part->homeY / ONE_PIXEL - 16,
               luigi->part->homeZ / ONE_PIXEL, Q8(4.0));
    HERO_WALK(luigi);
    self->state = bounce_bros_luigi_arrive;
}

static void bounce_bros_luigi_arrive(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        HERO_STAND_STILL(luigi);
        self->state = bounce_bros_wait_mario;
    }
}

static void bounce_bros_wait_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->state == 0)
    {
        luigi->path_start(16);
        self->state = bounce_bros_get_ready;
    }
}

static void bounce_bros_get_ready(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_PLAY(luigi, ONLY_ACTION, SPRITE_LUIGI_GET_READY, ANIM_HOLD_LAST);
        self->state = bounce_bros_wind_up;
    }
}

static void bounce_bros_wind_up(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_ACT(luigi, HERO_WIND_UP);
        self->state = bounce_bros_jump;
    }
}

static void bounce_bros_jump(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_TO(luigi, mario->aim_x(), mario->aim_y(), 60, 64, Q8(4.0));
        HERO_ACT(luigi, HERO_JUMP);
        luigi->timing &= 0xFFF;
        self->state = bounce_bros_over_mario;
    }
}

/* Luigi comes down on Mario: B for the high jump, A for the advanced form. */
static void bounce_bros_over_mario(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    /* at the top of Luigi's arc, Mario winds up to be bounced up */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)))
    {
        play_sound(SE_WIND_UP, -1);
        HERO_PLAY(mario, MARIO_BOUNCE_TOSS, SPRITE_MARIO_BOUNCE, ANIM_LOOP);
    }

    /* the timing windows, counted from the end of Luigi's way */
    s32 perFrame = luigi->motionStart;
    s32 slowStart = perFrame * -8 + PATH_END;
    s32 pressStart = PATH_END + perFrame * -4;
    s32 goOnFrom = pressStart;
    s32 pressEnd = perFrame * 10 + PATH_END;

    /* until the press window is over, Luigi has not arrived */
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    /* nothing is pressed yet: the button is waited for */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* the slow motion starts, and the background dims */
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with
         * the advanced one */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else
             * only a glimpse */
            if (gWorld->advance == ADVANCE_KNOWN)
                hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
            else if (gWorld->advance == ADVANCE_HINT)
                hero_show_button(mario, BUTTON_IF_LEARNED, 24, 0, BUTTON_TAP);

            /* A in time: the advanced form, and the word ADVANCE shows */
            if (gWorld->advance != ADVANCE_NONE && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
            {
                battle_word_show(WORD_ADVANCE, mario, 46, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);
                    bros_undim_background();
                }

                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_ADVANCED << 12;
            }
            else if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                /* B in time: the word OK appears over Luigi */
                battle_word_show(WORD_OK, luigi, 46, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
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

        /* the button was not pressed in time: a miss */
        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            /* A miss in such a window */
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_MISSED << 12;
                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
                hero_hide_button(mario);
            }
            else if (luigi->progress <= pressEnd &&
                     (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    hero_hide_button(mario);
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    /* the result of the press decides what Luigi does next */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd))
    {
        /* a hit: the normal form, Luigi drops on Mario */
        if (result == TIMING_HIT)
        {
            luigi->timing &= 0xFFF;
            self->state = bounce_bros_good_drop;
            self->state(self);
            return;
        }

        /* the advanced form: Mario jumps next */
        if (result == TIMING_ADVANCED)
        {
            luigi->timing &= 0xFFF;
            self->state = bounce_adv_mario_jump;
            self->state(self);
            return;
        }
    }

    /* the window opens: the cue is given and Luigi flaps */
    if (luigi->step_reached(pressStart))
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        HERO_PLAY(luigi, LUIGI_BOUNCE_FLAP, SPRITE_LUIGI_BOUNCE, ANIM_LOOP);
    }

    /* the window ends with another cue */
    if (luigi->step_reached(pressEnd))
        battle_raise_events(BATTLE_EVENT_CUE);

    /* Luigi has come down: he swings, and falls on Mario's aim point */
    if (luigi->arrived)
    {
        play_sound(SE_SWING, -1);

        if (IN_PLAY(luigi))
        {
            /* he is set to fall toward Mario's aim point */
            path_set_end(luigi, mario->aim_x(), mario->aim_y(), mario->aim_z() - 12, -1);
            path_set_accel(luigi, 0, Q8(0.2));
        }

        HERO_ACT(luigi, HERO_FALL);
        luigi->timing &= 0xFFF;
        self->state = bounce_bros_weak_land;
    }
}

/* ==========================================================================
 * Luigi misses: Mario is pressed flat
 * ========================================================================== */

/* Without a press Luigi sinks in and Mario is pressed flat. */
static void bounce_bros_weak_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_accel_step(luigi);

    s32 bZ = luigi->pos.z / ONE_PIXEL;
    s32 aTop = mario->ofsZ;
    if (bZ < aTop)
    {
        if (mario->sprite->scaleY == Q8(1.0))
            play_sound(SE_SOFT_LANDING, -1);

        mario->sprite->scaleY = DIV(bZ << 8, aTop);
    }

    if (luigi->arrived)
    {
        HERO_ACT(luigi, HERO_WIND_UP);
        self->state = bounce_bros_low_jump;
    }
}

static void bounce_bros_low_jump(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            luigi->jump_over(target, 60);
            path_set_jump_speed(luigi, Q8(6.0));
        }

        HERO_ACT(luigi, HERO_JUMP);
        luigi->timing &= 0xFFF;
        self->state = bounce_bros_low_fly;
    }
}

/* ==========================================================================
 * The low bounce and the good landing
 * ========================================================================== */

/* Luigi bounces low onto the target. B in time makes the hit; then Mario springs back to full size and
 * Luigi jumps home. */
static void bounce_bros_low_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(luigi);
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    /* nothing pressed yet: the press is waited for */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* the slow motion starts before the window, and the background dims */
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the B button is shown in its window */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            /* B in time: the word GOOD shows, and the hit is good */
            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, -42, 0);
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

    /* no press in time: a miss */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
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
            /* a press too early, or the wrong button, is a miss */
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
                    battle_word_show(WORD_MISS, luigi, -42, 0);
                }
            }
        }
    }

    /* the result decides how strong the hit is */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press hits harder than a weak one */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_LOW_GOOD);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_LOW_WEAK);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }

        /* Luigi's hit lands on the target */
        s32 contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->pos.count++;

        /* a hit that touches the enemy sends Luigi back home */
        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        /* the effect of the hit: a good one or a weak one */
        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);

        /* the press is used up, and Luigi has arrived */
        luigi->timing &= 0xFFF;
        luigi->arrived = 1;
    }

    /* Mario springs back to his full size, little by little */
    if (mario->sprite->scaleY < Q8(1.0))
    {
        mario->sprite->scaleY += 8;
        if (mario->sprite->scaleY > Q8(1.0))
            mario->sprite->scaleY = Q8(1.0);
    }

    /* at the top of his jump, Luigi's pose changes to the fall */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)) && IN_PLAY(luigi))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* at the end of his way, Luigi bumps down and starts a low jump */
    if (luigi->step_reached(PATH_END))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY(luigi, LUIGI_BOUNCE_LOW_JUMP, SPRITE_LUIGI_BOUNCE, ANIM_LOOP);
    }

    /* Luigi has arrived: Mario walks home, and Luigi jumps home */
    if (luigi->arrived)
    {
        HERO_GO_HOME(mario, Q8(3.0));
        HERO_WALK(mario);
        mario->walk_to_end();
        play_sound(SE_BRO_JUMP, -1);

        HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, luigi->baseZ / ONE_PIXEL + 40, Q8(7.8));
        luigi->crouch_and_jump();
    }
}

static void bounce_bros_good_drop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (IN_PLAY(luigi))
    {
        path_set_end(luigi, mario->aim_x(), mario->aim_y(), mario->aim_z() - 16, -1);
        path_set_accel(luigi, 0, Q8(0.7));
    }

    HERO_ACT(luigi, HERO_FALL);
    luigi->timing &= 0xFFF;
    self->state = bounce_bros_good_land;
}

/* Luigi lands on Mario and squashes him flat. Then he jumps high. */
static void bounce_bros_good_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 limitA = PATH_END;
    s32 limitB = PATH_END;

    path_accel_step(luigi);

    s32 z = luigi->pos.z / ONE_PIXEL;
    s32 ofsZ = mario->ofsZ;

    /* Mario is squashed as Luigi comes down on him */
    if (z < ofsZ)
    {
        /* the landing sound and pose come once, at the first touch */
        if (mario->sprite->scaleY == Q8(1.0))
        {
            play_sound(SE_SOFT_LANDING, -1);
            HERO_PLAY(luigi, LUIGI_BOUNCE_LAND, SPRITE_LUIGI_BOUNCE, ANIM_HOLD_LAST);
        }

        mario->sprite->scaleY = DIV(z << 8, ofsZ);
    }

    /* the cue is given at the end of Luigi's way */
    if (luigi->step_reached(limitA))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (luigi->step_reached(limitB))
        battle_raise_events(BATTLE_EVENT_CUE);

    /* Luigi has landed: an effect shows it, and he jumps high */
    if (luigi->arrived)
    {
        effect_spawn_at(EFFECT_ON_BRO, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        self->state = bounce_bros_high_jump;
    }
}

static void bounce_bros_high_jump(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            luigi->jump_over(target, 100);
            path_set_jump_speed(luigi, Q8(6.0));
        }

        HERO_ACT(luigi, HERO_JUMP);
        luigi->timing &= 0xFFF;
        self->state = bounce_bros_high_rise;
    }
}

/* ==========================================================================
 * Mario springs back, then Luigi's high jump
 * ========================================================================== */

/* Mario springs back to his size and walks half the way to the target; A at the top of Luigi's jump makes him
 * follow. */
static void bounce_bros_high_rise(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    path_step(luigi);

    /* Mario springs back to full size */
    if (mario->sprite->scaleY < Q8(1.0))
    {
        mario->sprite->scaleY += Q8(0.0625);

        if (mario->sprite->scaleY >= Q8(1.0))
        {
            mario->sprite->scaleY = Q8(1.0);

            /* halfway between Mario and the target: he walks there */
            HERO_GO_TO(mario, ((target->baseX + mario->baseX) / ONE_PIXEL + target->ofsX) / 2,
                       ((target->baseY + mario->baseY) / ONE_PIXEL + target->ofsY) / 2, 0, Q8(4.0));
            HERO_WALK(mario);
            mario->walk_to_end();
        }
    }

    /* at the top of Luigi's jump, he falls */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)) && IN_PLAY(luigi))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* the A window is worked out from Luigi's height and speed */
    s32 pressEnd = DIV(luigi->ground << 14, luigi->dhStep);
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressEnd + perFrame * -4;
    s32 pressStart = pressEnd + perFrame * -2;
    s32 goOnFrom = pressStart;
    pressEnd += perFrame * 10;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        /* the slow motion starts before the window */
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the A button shows over Mario in its window */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 0, -34, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                /* A in time: the word GOOD appears over Mario */
                battle_word_show(WORD_GOOD, mario, -22, -34);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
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
        /* the window is over without a press: a miss */
        if (luigi->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_MISSED << 12;
            body_speed_slow(mario, luigi, target, 100);
            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (luigi->progress <= pressEnd)
        {
            /* a press too early, with A or B, is a miss */
            if ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -22, -34);
                }
            }
        }
    }

    /* the result: a good press sends Mario on to his own bounce */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        /* the good press: Mario winds up for his own bounce */
        luigi->timing &= 0xFFF;
        self->state = bounce_bros_mario_wind_up;
        self->state(self);
        return;
    }

    /* the window opens: Mario leaps */
    if (luigi->step_reached(pressStart) && IN_PLAY(mario))
    {
        sprite_set_action(mario, MARIO_BOUNCE_LEAP, SPRITE_MARIO_BOUNCE, 0);
        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    /* the window is over: Mario stands still and Luigi falls */
    if (luigi->progress >= pressEnd)
    {
        HERO_STAND_STILL(mario);
        luigi->timing &= 0xFFF;
        self->state = bounce_bros_high_fall;
    }
}

/* Luigi falls from his high jump: B in time makes a good hit, then Mario walks home and Luigi jumps back
 * to his place. */
static void bounce_bros_high_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    path_step(luigi);

    /* the end of his way: Luigi bumps and starts a high jump */
    if (luigi->step_reached(pressEnd))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY(luigi, LUIGI_BOUNCE_HIGH_JUMP, SPRITE_LUIGI_BOUNCE, ANIM_LOOP);
    }

    /* the windows for B, counted from the end of the way */
    s32 perFrame = luigi->motionStart;
    s32 slowStart = PATH_END + perFrame * -10;
    s32 pressStart = PATH_END + perFrame * -7;
    s32 pathEnd = PATH_END;
    pressEnd = pathEnd + perFrame * 5;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* the B button shows over Luigi in its window */
        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                /* B in time: the word GOOD appears over Luigi */
                battle_word_show(WORD_GOOD, luigi, -42, 0);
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

    /* no press in time: a miss */
    if (luigi->timing >> 12 == TIMING_PENDING)
    {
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
                /* a press too early is a miss, with the word MISS */
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, -42, 0);
                }
            }
        }
    }

    /* the press decides how good the hit is */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press gives the stronger hit */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_HIGH_GOOD);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_HIGH_WEAK);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }

        /* Luigi's hit lands on the target */
        s32 contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->pos.count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);

        /* Luigi has arrived */
        luigi->timing &= 0xFFF;
        luigi->arrived = 1;
    }

    /* until Luigi has arrived, nothing else happens */
    if (!luigi->arrived)
        return;

    /* Mario walks home, and Luigi jumps to his place */
    HERO_GO_HOME(mario, Q8(3.0));
    HERO_WALK(mario);
    mario->walk_to_end();

    play_sound(SE_BRO_JUMP, -1);
    HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                 luigi->part->homeZ / ONE_PIXEL, luigi->baseZ / ONE_PIXEL + 40, Q8(7.8));
    luigi->crouch_and_jump();
}

static void bounce_bros_mario_wind_up(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    HERO_ACT(mario, HERO_WIND_UP);
    self->state = bounce_bros_mario_jump;
}

static void bounce_bros_mario_jump(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        effect_spawn_at(EFFECT_LEAP, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);

        if (IN_PLAY(mario))
        {
            path_set_end(mario, luigi->aim_x(), luigi->aim_y(), luigi->baseZ / ONE_PIXEL, -1);
            path_set_accel(mario, Q8(6.0), 0);
        }

        HERO_ACT(mario, HERO_JUMP);
        self->state = bounce_bros_mario_join;
    }
}

static void bounce_bros_mario_join(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_accel_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_TAKE_HOLD, -1);
        HERO_PLAY(mario, BOUNCE_PAIR_JOIN, SPRITE_MARIO_BOUNCE, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, BOUNCE_PAIR_JOIN, SPRITE_LUIGI_BOUNCE, ANIM_HOLD_LAST);
        self->state = bounce_bros_joint_dive;
    }
}

static void bounce_bros_joint_dive(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_DIVE, -1);

        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            path_set_accel(luigi, 0, Q8(2.0));
        }

        luigi->timing &= 0xFFF;
        self->state = bounce_bros_joint_fall;
    }
}

/* ==========================================================================
 * Mario and Luigi come down together
 * ========================================================================== */

/* Mario and Luigi come down together, Mario on Luigi's place. B in time makes the joint hit, and then both
 * go back. */
static void bounce_bros_joint_fall(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressStart = PATH_END;
    s32 slowStart = PATH_END;
    s32 pressEnd = PATH_END;
    path_accel_step(luigi);

    /* Mario is drawn at Luigi's place: the two move as one */
    mario->pos.x = luigi->pos.x;
    mario->pos.y = luigi->pos.y;
    mario->pos.z = luigi->pos.z;

    /* at the end of the way, both bounce */
    if (luigi->step_reached(pressEnd))
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY(mario, BOUNCE_PAIR_BOUNCE, SPRITE_MARIO_BOUNCE, ANIM_LOOP);
        HERO_PLAY(luigi, BOUNCE_PAIR_BOUNCE, SPRITE_LUIGI_BOUNCE, ANIM_LOOP);
    }

    if (luigi->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (luigi->step_reached(pressEnd))
        battle_raise_events(BATTLE_EVENT_CUE);

    /* both return after the hit */
    gWorld->bothReturn = 1;
    s32 perFrame = luigi->motionStart;
    slowStart = -(perFrame * 10) + PATH_END;
    pressStart = PATH_END + perFrame * -6;
    pressEnd = perFrame * 6 + PATH_END;
    s32 pathEnd = PATH_END;

    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                /* B in time: the word GREAT appears over Luigi */
                battle_word_show(WORD_GREAT, luigi, -42, 0);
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
        /* the window is over without a press: a miss */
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
                    battle_word_show(WORD_MISS, luigi, -42, 0);
                }
            }
        }
    }

    /* the press decides how strong the joint hit is */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press: the stronger joint hit */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_JOINT_GOOD);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_JOINT_WEAK);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->pos.count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_3, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_3, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);

        luigi->timing &= 0xFFF;
        luigi->arrived = 1;
    }

    /* the return starts only when Luigi has arrived */
    gWorld->bothReturn = 0;
    if (luigi->arrived)
        self->state = bounce_bros_joint_return;
}

static void bounce_bros_joint_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 40, Q8(7.8));
        mario->crouch_and_jump();
        play_sound(SE_BRO_JUMP, -1);

        HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, luigi->baseZ / ONE_PIXEL + 40, Q8(7.8));
        luigi->crouch_and_jump();
    }
}

/* ==========================================================================
 * The advanced form: Mario and Luigi
 * ========================================================================== */

static void bounce_adv_mario_jump(Actor *self)
{
    gWorld->advance = ADVANCE_RUNNING;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    actor_load_touch_box(mario, 0);
    play_sound(SE_BRO_JUMP, -1);

    if (IN_PLAY(mario))
    {
        s32 ofsZ = -mario->boxMaxZ;

        path_set_end(mario, luigi->aim_x(), luigi->aim_y(), luigi->baseZ / ONE_PIXEL + ofsZ, -1);
        path_set_speed(mario, Q8(3.0));
    }

    HERO_ACT(mario, HERO_JUMP);
    self->state = bounce_adv_mario_join;
}

static void bounce_adv_mario_join(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (mario->arrived)
    {
        HERO_PLAY(mario, BOUNCE_PAIR_JOIN, SPRITE_MARIO_BOUNCE, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, BOUNCE_PAIR_JOIN, SPRITE_LUIGI_BOUNCE, ANIM_HOLD_LAST);
        HERO_JUMP_TO(luigi, luigi->aim_x() + 16, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 4, Q8(6.0));

        mario->pos.x = luigi->pos.x;
        mario->pos.y = luigi->pos.y;
        mario->pos.z = luigi->pos.z;
        effect_spawn_at(EFFECT_ON_BRO, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        luigi->timing &= 0xFFF;
        self->state = bounce_adv_land;
    }
}

/* Mario and Luigi come down together in the advanced form. B in time splits them; otherwise they bounce up
 * together. */
static void bounce_adv_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;
    s32 pathEnd = pressEnd;

    path_step(luigi);
    mario->pos.x = luigi->pos.x;
    mario->pos.y = luigi->pos.y;
    mario->pos.z = luigi->pos.z;

    s32 perFrame = luigi->motionStart;
    s32 slowStart = pressEnd + perFrame * -10;
    s32 pressStart = pressEnd + perFrame * -6;
    pressEnd += perFrame * 8;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                /* B in time: the word GOOD appears over Luigi */
                battle_word_show(WORD_GOOD, luigi, 46, 0);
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
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = luigi->timing >> 12;

    /* a good press splits the pair into the advanced form */
    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && result > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = bounce_adv_split;
        self->state(self);
        return;
    }

    /* at the end of the way, both bounce, and the fall sound plays */
    if (luigi->step_reached(PATH_END))
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY(mario, BOUNCE_PAIR_BOUNCE, SPRITE_MARIO_BOUNCE, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, BOUNCE_PAIR_BOUNCE, SPRITE_LUIGI_BOUNCE, ANIM_HOLD_LAST);
    }

    /* both have arrived: the joint jump */
    if (luigi->arrived)
        self->state = bounce_adv_joint_jump;
}

static void bounce_adv_joint_jump(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_PAIR_JUMP, -1);
        HERO_PLAY(mario, BOUNCE_PAIR_JUMP, SPRITE_MARIO_BOUNCE, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, BOUNCE_PAIR_JUMP, SPRITE_LUIGI_BOUNCE, ANIM_HOLD_LAST);

        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            luigi->jump_over(target, 42);
            path_set_jump_speed(luigi, Q8(8.0));
        }

        self->state = bounce_adv_joint_fly;
    }
}

static void bounce_adv_joint_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    mario->pos.x = luigi->pos.x;
    mario->pos.y = luigi->pos.y;
    mario->pos.z = luigi->pos.z;

    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY(mario, BOUNCE_PAIR_FALL, SPRITE_MARIO_BOUNCE, ANIM_HOLD_LAST);
        HERO_PLAY(luigi, BOUNCE_PAIR_FALL, SPRITE_LUIGI_BOUNCE, ANIM_HOLD_LAST);
        self->state = bounce_adv_joint_hit;
    }
}

/* When Luigi's jump ends, Mario hits the target with the joint attack. Both jump back to their places. */
static void bounce_adv_joint_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        gWorld->bothReturn = 1;
        mario->statusArg = 0;
        mario->statusExtra = Q8(1.0);

        /* Mario's hit lands; on spikes he is sent back home */
        s32 result = bro_attack_hit(mario, target, 0, 0,
                                    HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_GRADE(BOUNCE_HIT_ADV_JOINT) |
                                        HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->pos.count++;

        if (result == ATTACK_ON_SPIKES)
        {
            hero_start_return(mario);
            return;
        }

        /* the good-hit effect shows only if the target is still there, or stays up */
        if (target->part->hp > 0 || target->part->staysUp)
        {
            effect_spawn_at(EFFECT_GOOD_HIT_3, target->aim_x(), target->aim_y(), target->aim_z(), target);
        }

        gWorld->bothReturn = 0;

        /* both jump back to their places */
        play_sound(SE_BRO_JUMP, -1);
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 16, Q8(7.0));
        mario->crouch_and_jump();

        HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, luigi->baseZ / ONE_PIXEL + 16, Q8(7.0));
        luigi->crouch_and_jump();
    }
}

static void bounce_adv_split(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (IN_PLAY(mario))
        mario->state = bounce_adv_mario_aim;

    play_sound(SE_BRO_JUMP, -1);
    gWorld->pressOpen = A_BUTTON | B_BUTTON;
    HERO_PLAY(luigi, HERO_FLIP, SPRITE_LUIGI, ANIM_LOOP);

    if (IN_PLAY(luigi))
    {
        path_set_end(luigi, target->aim_x(), target->aim_y(), target->aim_z(), -1);
        luigi->jump_over(target, 32);
        path_set_jump_speed(luigi, Q8(8.0));
    }

    luigi->timing &= 0xFFF;
    self->state = bounce_adv_luigi_fly;
}

/* ==========================================================================
 * The advanced form: the hits of Luigi and Mario
 * ========================================================================== */

/* Should the target be gone meanwhile, Luigi just comes down. */
static void bounce_adv_luigi_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    path_step(luigi);

    if (target->side == SIDE_OUT)
    {
        body_speed_slow(mario, luigi, target, 100);
        bros_undim_background();
        if (IN_PLAY(luigi))
            luigi->state = bounce_adv_luigi_drop;

        return;
    }

    s32 pathEnd = PATH_END;
    s32 perFrame = luigi->motionStart;
    s32 slowStart = pathEnd + perFrame * -12;
    s32 pressStart = pathEnd + perFrame * -8;
    pressEnd -= perFrame * -2;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (luigi->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GREAT, luigi, 46, 0);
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
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    /* the press decides how hard Luigi hits */
    s32 result = luigi->timing >> 12;
    if (result != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press gives the stronger hit */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_ADV_LUIGI_GOOD);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_ADV_LUIGI_WEAK);
            luigi->statusArg = 0;
            luigi->statusExtra = Q8(1.0);
        }

        s32 contact = bro_attack_hit(luigi, target, 0, 0, hit);
        luigi->pos.count++;

        /* a hit that touches the target sends Luigi back */
        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(luigi);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                            luigi->pos.z / ONE_PIXEL, target);

        /* Luigi has arrived */
        luigi->timing &= 0xFFF;
        luigi->arrived = 1;
    }

    /* Luigi comes down with a stomp and starts his way back */
    if (luigi->arrived)
    {
        play_sound(SE_BUMP, -1);
        HERO_PLAY(luigi, HERO_STOMP, SPRITE_LUIGI, ANIM_HOLD_LAST);
        self->state = bounce_adv_luigi_return;
    }
}

static void bounce_adv_luigi_return(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_PLAY(luigi, HERO_FLIP_OFF, SPRITE_LUIGI, ANIM_HOLD_LAST);
        HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, luigi->baseZ / ONE_PIXEL + 32, Q8(7.0));
        self->state = bounce_adv_luigi_land;
    }
}

static void bounce_adv_luigi_land(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY(luigi, HERO_LAND, SPRITE_LUIGI, ANIM_HOLD_LAST);
        self->state = bounce_adv_luigi_end;
    }
}

static void bounce_adv_luigi_end(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        sprite_set_action(luigi, HERO_STAND, OWN_SPRITE, 0);
        luigi->sprite->flipX = 0;
        luigi->sprite->endMode = ANIM_LOOP;
        luigi->state = NULL;
    }
}

static void bounce_adv_luigi_drop(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_jump_step(luigi);

    if (luigi->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(luigi, Q8(4.0));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

/* Any enemy but Luigi's target, or that one if it is alone */
static void bounce_adv_mario_aim(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;
    u32 candidates = 0;

    /* candidates: enemies that can be targeted, other than the current target */
    for (s32 index = 0; index < 6; index++)
    {
        ActorPart *enemy = gWorld->slots[index];

        if (enemy->body.side == SIDE_ENEMY && !enemy->untargetable && enemy != self->target->part)
        {
            candidates++;

            /* every candidate has the same chance to be picked */
            if (rand_below(candidates, mt19937_next()) == 0)
                target = &enemy->body;
        }
    }

    self->target = target;
    play_sound(SE_BRO_JUMP, -1);
    HERO_PLAY(mario, HERO_FLIP, SPRITE_MARIO, ANIM_LOOP);

    /* Mario jumps over the target, if he is in play */
    if (IN_PLAY(mario))
    {
        path_set_end(mario, target->aim_x(), target->aim_y(), target->aim_z(), -1);
        mario->jump_over(target, 42);
        path_set_jump_speed(mario, Q8(5.0));
    }

    mario->timing &= 0xFFF;
    self->state = bounce_adv_mario_fly;
}

/* Mario flies down on the target in the advanced form. A in time makes the hit; then he stomps down and
 * goes back. */
static void bounce_adv_mario_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressEnd = PATH_END;

    path_step(mario);

    /* the target is gone: Mario just comes down */
    if (target->side == SIDE_OUT)
    {
        body_speed_slow(mario, luigi, target, 100);
        bros_undim_background();
        if (IN_PLAY(mario))
            mario->state = bounce_adv_mario_drop;

        return;
    }

    s32 pathEnd = PATH_END;
    s32 perFrame = mario->motionStart;
    s32 slowStart = pathEnd + perFrame * -12;
    s32 pressStart = pathEnd + perFrame * -8;
    pressEnd -= perFrame * -2;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 20);
            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);

            if (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON)
            {
                /* A in time: the word GREAT appears over Mario */
                battle_word_show(WORD_GREAT, mario, 46, 0);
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
                /* a press too early is a miss, with the word MISS */
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, 0);
                }
            }
        }
    }

    /* the press decides how hard the hit is */
    s32 result = mario->timing >> 12;
    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;

        /* a good press gives the stronger hit */
        if (result > TIMING_MISSED)
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_ADV_MARIO_GOOD);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }
        else
        {
            hit = (HIT_LUIGI | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  HIT_GRADE(BOUNCE_HIT_ADV_MARIO_WEAK);
            mario->statusArg = 0;
            mario->statusExtra = Q8(1.0);
        }

        /* Mario's hit lands on the target */
        s32 contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->pos.count++;

        /* a hit that touches the target sends Mario back */
        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                            mario->pos.z / ONE_PIXEL, target);

        /* Mario has arrived */
        mario->timing &= 0xFFF;
        mario->arrived = 1;
    }

    if (mario->arrived == 0)
        return;

    /* Mario stomps down, and starts his way back */
    play_sound(SE_BUMP, -1);
    HERO_PLAY(mario, HERO_STOMP, SPRITE_MARIO, ANIM_HOLD_LAST);
    self->state = bounce_adv_mario_return;
}

static void bounce_adv_mario_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        HERO_PLAY(mario, HERO_FLIP_OFF, SPRITE_MARIO, ANIM_HOLD_LAST);
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 32, Q8(7.0));
        self->state = bounce_adv_mario_land;
    }
}

static void bounce_adv_mario_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY(mario, HERO_LAND_KNEELING, SPRITE_MARIO, ANIM_HOLD_LAST);
        self->state = bounce_adv_mario_end;
    }
}

static void bounce_adv_mario_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
        mario->sprite->flipX = 0;
        mario->sprite->endMode = ANIM_LOOP;
        mario->state = NULL;
    }
}

static void bounce_adv_mario_drop(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_jump_step(mario);

    if (mario->arrived)
    {
        play_sound(SE_BRO_HURRY, -1);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }
}
