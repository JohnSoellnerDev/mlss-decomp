/* Splash Bros. (gMarioBrosAttacks[0]): Mario jumps on Luigi's head and from there high up; Luigi joins him on
 * the B button, and both drop on the target. In the advanced form Mario bounces off Luigi a second time. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/bros/hero_moves.h"
#include "battle/bros/splash_bros.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void splash_bros_line_up(struct Actor *self);
static void splash_bros_mario_arrive(struct Actor *self);
static void splash_bros_wait_luigi(struct Actor *self);
static void splash_bros_wind_up(struct Actor *self);
static void splash_bros_leap(struct Actor *self);
static void splash_bros_land_on_luigi(struct Actor *self);
static void splash_bros_spring(struct Actor *self);
static void splash_bros_low_drop(struct Actor *self);
static void splash_bros_low_return(struct Actor *self);
static void splash_bros_soar(struct Actor *self);
static void splash_bros_reach_top(struct Actor *self);
static void splash_bros_glide(struct Actor *self);
static void splash_bros_over_target(struct Actor *self);
static void splash_bros_solo_dive_start(struct Actor *self);
static void splash_bros_solo_dive(struct Actor *self);
static void splash_bros_solo_return(struct Actor *self);
static void splash_bros_luigi_walk(struct Actor *self);
static void splash_bros_luigi_stop(struct Actor *self);
static void splash_bros_luigi_join(struct Actor *self);
static void splash_bros_idle(struct Actor *self);
static void splash_bros_luigi_wind_up(struct Actor *self);
static void splash_bros_pair_dive_start(struct Actor *self);
static void splash_bros_pair_dive(struct Actor *self);
static void splash_bros_pair_return(struct Actor *self);
static void splash_bros_luigi_leap(struct Actor *self);
static void splash_bros_luigi_catch(struct Actor *self);
static void splash_bros_pair_hang(struct Actor *self);
static void splash_adv_turn_back(struct Actor *self);
static void splash_adv_drop_start(struct Actor *self);
static void splash_adv_land_on_luigi(struct Actor *self);
static void splash_adv_low_hit(struct Actor *self);
static void splash_adv_low_bounce(struct Actor *self);
static void splash_adv_low_land(struct Actor *self);
static void splash_adv_low_return(struct Actor *self);
static void splash_adv_launch(struct Actor *self);
static void splash_adv_rise(struct Actor *self);
static void splash_adv_dive_start(struct Actor *self);
static void splash_adv_dive(struct Actor *self);
static void splash_adv_bounce_off(struct Actor *self);
static void splash_adv_tumble(struct Actor *self);
static void splash_adv_return(struct Actor *self);

s32 splash_bros_start(struct Actor *self)
{
    struct BroStats *stats = gParty->bros - (self->part->id + 1);
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;

    self->part->damageScale = stats->jumpScale;
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    luigi->target = target;
    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;
    target->motionSpeed = 0x100;
    luigi->motionSpeed = 0x100;
    mario->motionSpeed = 0x100;
    self->state = splash_bros_line_up;
    luigi->count = 0;
    mario->count = 0;
    heroes_draw_in_front(target);

    return 1;
}

static void splash_bros_line_up(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    gWorld->brosMove = BROS_SPLASH;
    gWorld->advance =
        (gParty->bros[PARTY_MARIO].hintJump & 1) + (gParty->bros[PARTY_MARIO].advancedJump & 1) * 2;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    play_sound(SE_BRO_HURRY, -1);

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        struct ActorPart *part = luigi->part;

        path_set_end(luigi, part->homeX / ONE_PIXEL + 20, part->homeY / ONE_PIXEL - 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(luigi, 0x300);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        luigi->sprite->flipX =
            ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
        luigi->sprite->endMode = ANIM_LOOP;
    }

    luigi->walk_to_end();

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        struct ActorPart *part = mario->part;

        path_set_end(mario, part->homeX / ONE_PIXEL - 34, part->homeY / ONE_PIXEL + 16,
                     part->homeZ / ONE_PIXEL, -1);

        path_set_speed(mario, 0x400);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        mario->sprite->flipX =
            ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
        mario->sprite->endMode = ANIM_LOOP;
    }

    self->state = splash_bros_mario_arrive;
}

static void splash_bros_mario_arrive(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_STAND, OWN_SPRITE, 0);
            mario->sprite->flipX = 0;
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = splash_bros_wait_luigi;
    }
}

static void splash_bros_wait_luigi(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (gWorld->slots[SLOT_LUIGI]->body.state == NULL)
    {
        mario->path_start(16);

        self->state = splash_bros_wind_up;
    }
}

static void splash_bros_wind_up(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_WIND_UP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_GET_READY, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SPLASH_BEND, SPRITE_LUIGI_SPLASH, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = splash_bros_leap;
    }
}

static void splash_bros_leap(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, luigi->baseX / ONE_PIXEL + luigi->ofsX,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, luigi->baseZ / ONE_PIXEL + luigi->ofsZ - 12,
                         -1);

            u16 peak = 47;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x466);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_LEAP, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->work[PRESS_HITS] = 0;
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = splash_bros_land_on_luigi;
    }
}

/* Mario falls on Luigi's head and squeezes him; A on time takes him high up. */
static void splash_bros_land_on_luigi(struct Actor *self)
{
    struct Actor *luigi;
    struct Actor *target;
    s32 slowStart;
    s32 pressStart;
    s32 pathEnd;
    s32 perFrame;
    s32 pressEnd;
    s32 ofs;

    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressStart = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressStart - perFrame * 8;
    pressStart -= perFrame * 4;
    pressEnd = pathEnd + perFrame * 6;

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
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_OK, mario, 46, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && result == TIMING_HIT)
    {
        if (mario->work[PRESS_HITS] == 0)
            effect_spawn_at(EFFECT_ON_BRO, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, mario);
        mario->work[PRESS_HITS] = 1;
    }

    if (mario->step_reached(slowStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (mario->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);
    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_SOFT_LANDING, -1);
        sprite_set_action(mario, MARIO_SPLASH_VAULT, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->hold = 1;
    }

    ofs = luigi->ofsZ - 9;
    if (mario->posZ < mario->baseZ && mario->posZ < luigi->posZ + ofs * ONE_PIXEL)
        luigi->sprite->scaleY = DIV(mario->posZ, ofs);

    if (mario->arrived)
        self->state = splash_bros_spring;
}

/* Luigi stretches again. Without the press Mario only gets a low jump onto the target out of it. */
static void splash_bros_spring(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->sprite->scaleY < 0x100)
    {
        luigi->sprite->scaleY += 0x10;
        if (luigi->sprite->scaleY < 0x100)
            return;
        luigi->sprite->scaleY = 0x100;
    }

    luigi->sprite->scaleY = 0x100;

    if (mario->work[PRESS_HITS] == 1)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = splash_bros_soar;
        return;
    }

    mario->sprite->hold = 0;
    mario->sprite->animSpeed = 8;
    mario->sprite->endMode = ANIM_HOLD_LAST;
    play_sound(SE_BRO_JUMP, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                     target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ, -1);

        path_set_height_over(mario, target, 60);
        path_set_jump_speed(mario, 0x566);
    }

    mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
    self->state = splash_bros_low_drop;
}

static void splash_bros_low_drop(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -42, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (1 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (0 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }

        contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        mario->arrived = 1;
    }

    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_HIT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_SIT_DROP, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }
    }

    if (mario->arrived)
        self->state = splash_bros_low_return;
}

static void splash_bros_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x300);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 40;
            path_set_jump_speed(mario, 0x7CC);
        }

        mario->crouch_and_jump();
    }
}

static void splash_bros_soar(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        luigi->state = splash_bros_luigi_walk;

    play_sound(SE_BRO_JUMP, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX, mario->baseY / ONE_PIXEL + mario->ofsY, 0,
                     -1);
        mario->arcHeight = mario->baseZ / ONE_PIXEL + 50;
        path_set_jump_speed(mario, 0x800);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    self->state = splash_bros_reach_top;
}

static void splash_bros_reach_top(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    s32 whole = mario->dhStep;
    s32 rise = mario->ground;
    if (mario->step_reached_at(DIV(rise << 14, whole)))
    {
        play_sound(SE_LIFT_OFF, -1);
        mario->path_start(12);

        self->state = splash_bros_glide;
    }
}

static void splash_bros_glide(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;
    s32 z;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            z = mario->posZ / ONE_PIXEL;
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, z, -1);

            u16 peak = 40;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x533);
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = splash_bros_over_target;
    }
}

/* Mario floats over to the target. B brings Luigi up to him, A (once the advanced form is known) takes Mario
 * back to Luigi, without a press he drops alone. */
static void splash_bros_over_target(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;
    s32 goOnFrom;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_step(mario);
    pressEnd = DIV(mario->ground << 14, mario->dhStep);
    perFrame = mario->motionStart;
    slowStart = pressEnd - (((perFrame * 2 + perFrame) << 2) + perFrame);
    pressStart = pressEnd - perFrame * 10;
    goOnFrom = pressStart;
    pressEnd += perFrame * 8;

    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 30);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        /* The window in which the attack splits: Luigi's button goes on with the normal form, Mario's with the advanced one */
        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(luigi, B_BUTTON, 0, -36, BUTTON_TAP);

            /* Mario's button for the advanced form of a Bros. Attack: always shown once it is known, else only a glimpse */
            if (gWorld->advance == ADVANCE_KNOWN)
                hero_show_button(mario, A_BUTTON, 0, -36, BUTTON_TAP);
            else if (gWorld->advance == ADVANCE_HINT)
                hero_show_button(mario, BUTTON_IF_LEARNT, 0, -36, BUTTON_TAP);
            if (gWorld->advance != ADVANCE_NONE && (gSys.keys[1].pressed & A_BUTTON))
            {
                battle_word_show(WORD_ADVANCE, mario, 22, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_ADVANCED << 12);
            }
            else if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 22, 0);
                hero_hide_button(luigi);
                hero_hide_button(mario);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            /* A miss in such a window */
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;

                mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                body_speed_slow(mario, luigi, target, 100);

                bros_undim_background();
                hero_hide_button(luigi);
                hero_hide_button(mario);
            }
            else if (mario->progress <= pressEnd && (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);
                    hero_hide_button(mario);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 22, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd))
    {
        if (result == TIMING_HIT)
        {
            mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = splash_bros_luigi_join;
            self->state(self);

            return;
        }

        if (result == TIMING_ADVANCED)
        {
            mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
            self->state = splash_adv_turn_back;
            self->state(self);

            return;
        }
    }

    if (mario->step_reached(pressStart))
    {
        battle_raise_events(BATTLE_EVENT_CUE);
        luigi->sprite->hold = 0;
    }

    if (mario->step_reached(pressEnd))
        luigi->sprite->hold = 1;

    if (mario->arrived)
    {
        mario->path_start(16);

        effect_spawn_at(EFFECT_NONE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        self->state = splash_bros_solo_dive_start;
    }
}

static void splash_bros_solo_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);
            path_set_accel(mario, 0, 0xC0);
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = splash_bros_solo_dive;
    }
}

static void splash_bros_solo_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_accel_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 10;
    pressStart = pressEnd + perFrame * -7;
    pressEnd += perFrame * 5;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 40);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -20, 20, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GOOD, mario, -42, 20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -42, 20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (3 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (2 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }

        contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_2, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_2, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        mario->arrived = 1;
    }

    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_BUMP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_SPREAD, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }
    }

    if (mario->arrived)
        self->state = splash_bros_solo_return;
}

static void splash_bros_solo_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x300);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 40;
            path_set_jump_speed(mario, 0x7CC);
        }

        mario->crouch_and_jump();
    }
}

/* Meanwhile Luigi walks towards the target; he stops half way (splash_bros_luigi_stop). */
static void splash_bros_luigi_walk(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        path_set_end(luigi, target->baseX / ONE_PIXEL + target->ofsX,
                     target->baseY / ONE_PIXEL + target->ofsY, 0, -1);
        path_set_speed(luigi, 0x200);
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
        else
            sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

        luigi->sprite->flipX =
            ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
        luigi->sprite->endMode = ANIM_LOOP;
    }

    self->state = splash_bros_luigi_stop;
}

static void splash_bros_luigi_stop(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->progress >= PATH_END / 2)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SPLASH_BRACE, SPRITE_LUIGI_SPLASH, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->sprite->hold = 1;
        luigi->state = NULL;
    }
}

static void splash_bros_luigi_join(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        luigi->state = splash_bros_luigi_wind_up;
    self->state = splash_bros_idle;
}

/* Luigi's states run the attack until he has reached Mario. */
static void splash_bros_idle(struct Actor *self) {}

static void splash_bros_luigi_wind_up(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_WIND_UP, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_WIND_UP, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = splash_bros_luigi_leap;
}

/* Luigi hangs 30 px below Mario. */
static void splash_bros_pair_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);
    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ - 30 * ONE_PIXEL;

    if (mario->arrived)
    {
        play_sound(SE_HEAVE, -1);

        luigi->posX = mario->posX;
        luigi->posY = mario->posY;
        luigi->posZ = mario->posZ;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_WHEEL, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SPLASH_WHEEL, SPRITE_LUIGI_SPLASH, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        effect_spawn_at(EFFECT_PAIR_WHEEL, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL + 23, mario);

        self->state = splash_bros_pair_dive_start;
    }
}

static void splash_bros_pair_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ,
                         -1);
            path_set_accel(mario, 0, 0xC0);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_TURN_DOWN, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SPLASH_TURN_DOWN, SPRITE_LUIGI_SPLASH, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = splash_bros_pair_dive;
    }
}

static void splash_bros_pair_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 pressStart;
    s32 slowStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pathEnd = PATH_END;
    pressStart = PATH_END;

    path_accel_step(mario);
    gWorld->bothReturn = 1;
    perFrame = mario->motionStart;
    slowStart = pressStart + perFrame * -7;
    pressStart += perFrame * -5;
    pressEnd = pathEnd + perFrame * 7;

    if (mario->progress < pressEnd)
        mario->arrived = 0;
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(slowStart))
        {
            body_speed_slow(mario, luigi, target, 50);

            bros_dim_background(HIT_DIM_DEPTH, HIT_DIM_FRAMES);
        }

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, -20, 20, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, -42, 20);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, -42, 20);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (5 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_REACHES | HIT_LANDS_ON |
                   HIT_POPUP_ON_BODY) |
                  (4 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }

        contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_3, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_3, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        mario->arrived = 1;
    }

    luigi->posX = mario->posX;
    luigi->posY = mario->posY;
    luigi->posZ = mario->posZ;
    gWorld->bothReturn = 0;

    if (mario->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);

    if (mario->step_reached(PATH_END))
    {
        play_sound(SE_BUMP, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_DIVE, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SPLASH_DIVE, SPRITE_LUIGI_SPLASH, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }
    }

    if (mario->arrived)
        self->state = splash_bros_pair_return;
}

static void splash_bros_pair_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                         luigi->part->homeZ / ONE_PIXEL, -1);

            u16 peak = luigi->baseZ / ONE_PIXEL + 40;

            luigi->arcHeight = peak;
            path_set_jump_speed(luigi, 0x7CC);
        }

        luigi->crouch_and_jump();

        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                         mario->part->homeZ / ONE_PIXEL, -1);

            u16 peak = mario->baseZ / ONE_PIXEL + 40;

            mario->arcHeight = peak;
            path_set_jump_speed(mario, 0x7CC);
        }

        mario->crouch_and_jump();
    }
}

static void splash_bros_luigi_leap(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            path_set_end(luigi, mario->baseX / ONE_PIXEL + mario->ofsX,
                         mario->baseY / ONE_PIXEL + mario->ofsY, mario->baseZ / ONE_PIXEL - 30, -1);

            luigi->arcHeight = mario->baseZ / ONE_PIXEL + 20;
            path_set_jump_speed(luigi, 0x800);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, HERO_JUMP, SPRITE_MARIO, 0);
            else
                sprite_set_action(luigi, HERO_JUMP, SPRITE_LUIGI, 0);

            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = splash_bros_luigi_catch;
    }
}

static void splash_bros_luigi_catch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Sprite *spriteA;

    path_step(luigi);
    if (luigi->arrived)
    {
        effect_spawn_at(EFFECT_ON_BRO, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        play_sound(SE_SPIN_UP, -1);
        luigi->path_start(20);

        spriteA = mario->sprite;
        sprite_set_action(luigi, LUIGI_SPLASH_SPIN_UP, SPRITE_LUIGI_SPLASH, spriteA->frame);
        sprite_set_action(mario, spriteA->anim, spriteA->spriteId | ((spriteA->bank + 1) << 12),
                          spriteA->frame);

        self->state = splash_bros_pair_hang;
    }
}

static void splash_bros_pair_hang(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);
    if (luigi->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
            mario->state = splash_bros_pair_rise;
        luigi->state = NULL;
    }
}

/* Mario flies on until he is over Luigi, or back the way he came when Luigi is behind him. */
static void splash_adv_turn_back(struct Actor *self)
{
    struct Actor *mario;

    struct Actor *luigi;

    gWorld->advance = ADVANCE_RUNNING;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    if (luigi->baseX < mario->baseX)
    {
        mario->progress -= (mario->motionStart * mario->motionSpeed) / 128;
    }

    path_step(mario);
    if ((mario->posX - luigi->baseX) * (mario->baseX - luigi->baseX) <= 0)
    {
        mario->posX = luigi->baseX;
        mario->posY = luigi->baseY;
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_TURN_BACK, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->path_start(8);

        self->state = splash_adv_drop_start;
    }
}

static void splash_adv_drop_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, luigi->baseX / ONE_PIXEL + luigi->ofsX,
                         luigi->baseY / ONE_PIXEL + luigi->ofsY, luigi->baseZ / ONE_PIXEL + luigi->ofsZ - 8,
                         -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 32;
            path_set_jump_speed(mario, 0x300);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, LUIGI_SPLASH_CATCH, SPRITE_LUIGI_SPLASH, 0);
            luigi->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = splash_adv_land_on_luigi;
    }
}

/* Luigi has to throw Mario back up with B. */
static void splash_adv_land_on_luigi(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 zLimit;
    s32 perFrame;
    s32 slowStart;
    s32 goOnFrom;
    s32 pressStart;
    s32 pressEnd;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    path_step(mario);

    zLimit = luigi->ofsZ - 12;
    if (mario->posZ / ONE_PIXEL < zLimit)
    {
        if (luigi->sprite->scaleY == 0x100)
            play_sound(SE_SOFT_LANDING, -1);
        luigi->sprite->scaleY = DIV(mario->posZ, zLimit);
    }

    perFrame = mario->motionStart;
    slowStart = -(perFrame << 3) + PATH_END;
    goOnFrom = PATH_END - perFrame * 6;
    pressStart = goOnFrom;
    pressEnd = perFrame * 4 + PATH_END;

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
            hero_show_button(luigi, B_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & B_BUTTON)
            {
                battle_word_show(WORD_GOOD, luigi, 46, 0);
                hero_hide_button(luigi);
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= B_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(luigi);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & B_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(luigi);
                    battle_word_show(WORD_MISS, luigi, 46, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(goOnFrom, pressEnd) && result > TIMING_MISSED)
    {
        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = splash_adv_launch;
        self->state(self);

        return;
    }

    if (!mario->arrived)
        return;

    play_sound(SE_HOP, -1);

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX - 8,
                     target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ - 8,
                     -1);

        path_set_height_over(mario, target, 64);
        path_set_jump_speed(mario, 0x600);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, HERO_FLIP, SPRITE_MARIO, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_SPLASH_TOSS, SPRITE_LUIGI_SPLASH, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = splash_adv_low_hit;
}

static void splash_adv_low_hit(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;
    s32 result;

    path_step(mario);

    if (luigi->sprite->scaleY < 0x100)
    {
        luigi->sprite->scaleY += 16;
        if (luigi->sprite->scaleY > 0x100)
            luigi->sprite->scaleY = 0x100;
    }

    if (mario->arrived)
    {
        play_sound(SE_HIT, -1);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_FLAIL, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            sprite_set_action(luigi, HERO_STAND, SPRITE_LUIGI, 0);
            luigi->sprite->endMode = ANIM_LOOP;
        }

        mario->statusArg = 0;
        mario->statusExtra = 0x100;

        result = bro_attack_hit(mario, target, 0, 0,
                                HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | (6 << 8) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
        mario->count++;

        if (result == ATTACK_ON_SPIKES)
        {
            hero_start_return(mario);
            return;
        }

        if (target->part->hp > 0 || target->part->staysUp)
        {
            s32 aimX = target->baseX / ONE_PIXEL + target->ofsX;
            s32 aimY = target->baseY / ONE_PIXEL + target->ofsY;
            s32 aimZ = target->baseZ / ONE_PIXEL + target->ofsZ;

            effect_spawn_at(EFFECT_WEAK_HIT_3, aimX, aimY, aimZ, target);
        }

        mario->path_start(8);

        self->state = splash_adv_low_bounce;
    }
}

static void splash_adv_low_bounce(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        play_sound(SE_HOP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 60,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);

            mario->arcHeight = mario->baseZ / ONE_PIXEL + 40;
            path_set_jump_speed(mario, 0x500);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, HERO_FLIP_OFF, SPRITE_MARIO, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = splash_adv_low_land;
    }
}

static void splash_adv_low_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);
    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        mario->sprite->flipX = 1;

        self->state = splash_adv_low_return;
    }
}

static void splash_adv_low_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);
        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }
}

static void splash_adv_launch(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = self->target;

    play_sound(SE_LIFT_OFF, -1);
    effect_spawn_at(EFFECT_TOSS, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL, mario->posZ / ONE_PIXEL,
                    mario);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                     target->baseY / ONE_PIXEL + target->ofsY, target->baseZ / ONE_PIXEL + target->ofsZ + 60,
                     -1);

        path_set_height_over(mario, target, 64);
        path_set_jump_speed(mario, 0x600);
    }

    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_SPLASH_SPIN_FAST, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, LUIGI_SPLASH_TOSS, SPRITE_LUIGI_SPLASH, 0);
        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    self->state = splash_adv_rise;
}

static void splash_adv_rise(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (luigi->sprite->scaleY < 0x100)
    {
        luigi->sprite->scaleY += 16;
        if (luigi->sprite->scaleY > 0x100)
            luigi->sprite->scaleY = 0x100;
    }

    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->path_start(12);

        self->state = splash_adv_dive_start;
    }
}

static void splash_adv_dive_start(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *target = self->target;

    path_advance_flagged(mario);
    if (mario->arrived)
    {
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, target->baseX / ONE_PIXEL + target->ofsX,
                         target->baseY / ONE_PIXEL + target->ofsY,
                         target->baseZ / ONE_PIXEL + target->ofsZ - 4, -1);
            path_set_accel(mario, 0, 0xCC); /* start speed 0, acceleration 0.8 */
        }

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        self->state = splash_adv_dive;
    }
}

static void splash_adv_dive(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 pressEnd;
    s32 pathEnd;
    s32 perFrame;
    s32 slowStart;
    s32 pressStart;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;
    pressEnd = PATH_END;
    pathEnd = PATH_END;

    path_accel_step(mario);
    perFrame = mario->motionStart;
    slowStart = pressEnd - perFrame * 6;
    pressStart = pressEnd - perFrame * 4;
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

        if (mario->step_in_window(pressStart, pressEnd))
        {
            hero_show_button(mario, A_BUTTON, 24, 0, BUTTON_TAP);
            if (gSys.keys[1].pressed & A_BUTTON)
            {
                battle_word_show(WORD_GREAT, mario, 46, 0);
                hero_hide_button(mario);
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                }
                mario->timing = (mario->timing & 0xFFF) | (TIMING_HIT << 12);
            }
        }
    }
    if (mario->timing >> 12 == TIMING_PENDING)
    {
        if (mario->step_reached(pressEnd))
        {
            gWorld->pressDone |= A_BUTTON;

            mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

            body_speed_slow(mario, luigi, target, 100);

            bros_undim_background();
            hero_hide_button(mario);
        }
        else if (mario->progress <= pressEnd)
        {
            if ((gSys.keys[1].pressed & A_BUTTON) || (gSys.keys[1].pressed & (A_BUTTON | B_BUTTON)))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing = (mario->timing & 0xFFF) | (TIMING_MISSED << 12);

                    body_speed_slow(mario, luigi, target, 100);

                    bros_undim_background();
                    hero_hide_button(mario);
                    battle_word_show(WORD_MISS, mario, 46, 0);
                }
            }
        }
    }

    s32 result = mario->timing >> 12;

    if (result != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd))
    {
        s32 hit;
        s32 contact;

        if (result > TIMING_MISSED)
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES |
                   HIT_LANDS_ON | HIT_POPUP_ON_BODY) |
                  (8 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }
        else
        {
            hit = (HIT_MARIO | HIT_JUMP | HIT_BROS_ATTACK | HIT_AS_JUMP | HIT_PIERCES | HIT_REACHES |
                   HIT_LANDS_ON | HIT_POPUP_ON_BODY) |
                  (7 << 8);
            mario->statusArg = 0;
            mario->statusExtra = 0x100;
        }

        contact = bro_attack_hit(mario, target, 0, 0, hit);
        mario->count++;

        if (!(hit & HIT_PIERCES) && contact == 1)
        {
            hero_start_return(mario);
            return;
        }

        if (result > TIMING_MISSED)
            effect_spawn_at(EFFECT_GOOD_HIT_3, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);
        else
            effect_spawn_at(EFFECT_WEAK_HIT_3, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                            mario->posZ / ONE_PIXEL, target);

        mario->timing = (mario->timing & 0xFFF) | (TIMING_PENDING << 12);
        mario->arrived = 1;
    }

    if (mario->arrived == 0)
        return;

    effect_spawn_at(EFFECT_BOUNCE, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL, mario->posZ / ONE_PIXEL,
                    mario);
    if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
    {
        sprite_set_action(mario, MARIO_SPLASH_DRILL, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
    {
        sprite_set_action(luigi, HERO_STAND, SPRITE_LUIGI, 0);
        luigi->sprite->endMode = ANIM_LOOP;
    }

    self->state = splash_adv_bounce_off;
}

static void splash_adv_bounce_off(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            path_set_end(mario, mario->baseX / ONE_PIXEL + mario->ofsX - 60,
                         mario->baseY / ONE_PIXEL + mario->ofsY, 0, -1);
            mario->arcHeight = mario->baseZ / ONE_PIXEL + 40; /* the arc's peak */
            path_set_jump_speed(mario, 0x500);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_SPLASH_DRILL_OFF, SPRITE_MARIO_SPLASH, 0);
            mario->sprite->endMode = ANIM_LOOP;
        }

        self->state = splash_adv_tumble;
    }
}

static void splash_adv_tumble(struct Actor *self)
{
    struct Actor *mario;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    path_step(mario);
    if (mario->step_reached(PATH_END / 3) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, MARIO_SPLASH_SPIN_FAST, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    /* two thirds */
    if (mario->step_reached(PATH_END * 2 / 3) && (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY))
    {
        sprite_set_action(mario, MARIO_SPLASH_SPIN, SPRITE_MARIO_SPLASH, 0);
        mario->sprite->endMode = ANIM_LOOP;
    }

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        effect_spawn_at(EFFECT_LANDING, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                        mario->posZ / ONE_PIXEL, mario);
        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            sprite_set_action(mario, MARIO_KNOCKBACK_STAND, SPRITE_MARIO_KNOCKBACK, 0);
            mario->sprite->endMode = ANIM_HOLD_LAST;
        }

        self->state = splash_adv_return;
    }
}

static void splash_adv_return(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_HURRY, -1);

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            struct ActorPart *home = luigi->part;
            path_set_end(luigi, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(luigi, 0x400);
        }

        if (luigi->side == SIDE_HERO || luigi->side == SIDE_ENEMY)
        {
            if (luigi->part->id == PART_ID_MARIO)
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(luigi, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            luigi->sprite->flipX =
                ((struct PathEnds *)&luigi->targetX)->from >= ((struct PathEnds *)&luigi->targetX)->to;
            luigi->sprite->endMode = ANIM_LOOP;
        }

        luigi->walk_to_end();

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            struct ActorPart *home = mario->part;
            path_set_end(mario, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL, home->homeZ / ONE_PIXEL,
                         -1);
            path_set_speed(mario, 0x400);
        }

        if (mario->side == SIDE_HERO || mario->side == SIDE_ENEMY)
        {
            if (mario->part->id == PART_ID_MARIO)
                sprite_set_action(mario, ONLY_ACTION, SPRITE_MARIO_WALK, 0);
            else
                sprite_set_action(mario, ONLY_ACTION, SPRITE_LUIGI_WALK, 0);

            mario->sprite->flipX =
                ((struct PathEnds *)&mario->targetX)->from >= ((struct PathEnds *)&mario->targetX)->to;
            mario->sprite->endMode = ANIM_LOOP;
        }

        mario->walk_to_end();
    }
}
