/* The solo jump of Mario (gMarioSoloAttacks[0]). A press just before the landing makes the hit a good one.
 *
 * Luigi's jump (luigi_jump.cpp) has the same steps and the same press window: 8 frames before the landing to
 * 4 after it. A heavy bro does it at 1.6 times the speed and a light one at 0.4 times. What differs:
 *                                    Mario                 Luigi
 *   button                           A                     B
 *   run-up                           24 px at 3 a frame    35 px at 2 a frame
 *   rises above the target           38 px                 42 px
 *   bounces back from a weak hit     46 px                 56 px
 *   rises on the way home            22 px                 26 px
 *   walks home after a weak hit at   0x3CC                 0x399 */

#include "global.h"
#include "battle/actor.h"
#include "battle/bros/hero_moves.h"
#include "struct/party.h"
#include "battle/bros/solo_jump.h"
#include "battle/bros/timed_press.h"
#include "battle/damage.h"
#include "effect/battle_effects.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/script.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "battle/battle_draw.h"

/* Actor.dh when a body starts its fall: -0x1B3 in 8.8 fixed point, eased back toward 0 each frame */
#define BODY_SPEED_Z_START -0x1B3

static void mario_jump_step_forward(Actor *self);
static void mario_jump_arrive(Actor *self);
static void mario_jump_wind_up(Actor *self);
static void mario_jump_leap(Actor *self);
static void mario_jump_fly(Actor *self);
static void mario_jump_weak_pause(Actor *self);
static void mario_jump_weak_bounce(Actor *self);
static void mario_jump_weak_land(Actor *self);
static void mario_jump_weak_return(Actor *self);

static void mario_jump_good_hit(Actor *self);
static void mario_jump_good_pause(Actor *self);
static void mario_jump_good_bounce(Actor *self);
static void mario_jump_good_land(Actor *self);
static void mario_jump_good_end(Actor *self);
static void mario_jump_target_hit(Actor *self);
static void mario_jump_target_sink(Actor *self);
static void mario_jump_target_return(Actor *self);

bool mario_jump_start(Actor *self)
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

    target->motionSpeed = 0x100;
    luigi->motionSpeed = 0x100;
    mario->motionSpeed = 0x100;
    self->state = mario_jump_step_forward;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void mario_jump_step_forward(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = 0xA000 / 100;
        self->sprite->animSpeed = 160 * 16 / 100;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = 0x2800 / 100;
        self->sprite->animSpeed = 40 * 16 / 100;
    }

    effect_spawn_at(EFFECT_JUMP_PUFF, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                    mario->pos.z / ONE_PIXEL, mario);
    HERO_GO_TO(mario, mario->part->homeX / ONE_PIXEL + 24, mario->part->homeY / ONE_PIXEL,
               mario->part->homeZ / ONE_PIXEL, 0x300);
    HERO_WALK(mario);
    self->state = mario_jump_arrive;
}

static void mario_jump_arrive(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->arrived)
    {
        mario->path_start(2);
        self->state = mario_jump_wind_up;
    }
}

static void mario_jump_wind_up(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_ACT(mario, HERO_WIND_UP);
        self->state = mario_jump_leap;
    }
}

static void mario_jump_leap(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (IN_PLAY(mario))
        {
            path_set_end(mario, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            mario->jump_over(target, 38);
            path_set_jump_speed(mario, 0x680);
        }

        HERO_ACT(mario, HERO_JUMP);
        mario->timing &= 0xFFF;
        self->state = mario_jump_fly;
    }
}

/* On the way to the target, waiting for the A button. A target in the air (more than 8 px up) sinks under
 * Mario's weight. */
static void mario_jump_fly(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;
    s32 pressStart = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(mario);
    s32 perFrame = mario->motionStart;
    pressStart += perFrame * -8;
    s32 pressEnd = perFrame * 4 + pathEnd;
    if (mario->progress < pressEnd)
        mario->arrived = 0;

    if (mario->timing >> 12 == TIMING_PENDING)
    {
        /* a press of A in the window is a hit */
        if (mario->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON))
        {
            mario->timing &= 0xFFF;
            mario->timing |= TIMING_HIT << 12;
        }

        if (mario->timing >> 12 == TIMING_PENDING)
        {
            if (mario->step_reached(pressEnd))
            {
                gWorld->pressDone |= A_BUTTON;
                mario->timing &= 0xFFF;
                mario->timing |= TIMING_MISSED << 12;
            }
            else if (mario->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= A_BUTTON;

                if ((gWorld->pressOpen & ~A_BUTTON) == 0)
                {
                    mario->timing &= 0xFFF;
                    mario->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    s32 timing = mario->timing >> 12;

    /* a good press: the good hit starts */
    if (timing != TIMING_PENDING && mario->step_in_window(pathEnd, pressEnd) && timing > TIMING_MISSED)

    {
        mario->timing &= 0xFFF;
        self->state = mario_jump_good_hit;
        self->state(self);
        return;
    }

    s32 x = pressStart;
    if (x < 0)
        x = 0;
    if (x > S16_MAX)
        x = S16_MAX;
    if (mario->step_reached_at(x))
        battle_raise_events(BATTLE_EVENT_CUE);

    s32 dx = mario->dhStep;

    s32 dy = mario->ground;
    x = DIV(dy << 14, dx);

    /* at the top of the jump Mario starts to fall */
    if (mario->step_reached_at(x) && IN_PLAY(mario))
    {
        if (mario->part->id == PART_ID_MARIO)
            sprite_set_action(mario, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(mario, HERO_FALL, SPRITE_LUIGI, 0);

        mario->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (mario->step_reached(PATH_END))
    {
        /* the stomp picture plays when the path ends */
        HERO_PLAY(mario, HERO_STOMP, SPRITE_MARIO, ANIM_HOLD_LAST);

        if (target->baseZ > 8 * ONE_PIXEL)
        {
            target->target = mario;
            if (IN_PLAY(target))
                target->state = mario_jump_target_hit;
        }
    }

    if (!mario->arrived)
        return;

    /* the stomp lands: the sound, and the hit on the target */
    play_sound(SE_STOMP, -1);
    mario->statusArg = 0;
    mario->statusExtra = Q8(1.0);

    s32 result = bro_attack_hit(mario, target, 0, 0,
                                HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_GRADE(SOLO_WEAK) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->pos.count++;

    /* Mario lands on spikes: he goes back home */
    if (result == ATTACK_ON_SPIKES)
        hero_start_return(mario);
    else
        self->state = mario_jump_weak_pause;
}

static void mario_jump_weak_pause(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(0);
        self->state = mario_jump_weak_bounce;
    }
}

static void mario_jump_weak_bounce(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_JUMP_TO(mario, mario->aim_x() - 46, mario->aim_y(), 0, mario->baseZ / ONE_PIXEL + 16, 0x633);
        mario->timing &= 0xFFF;
        self->state = mario_jump_weak_land;
    }
}

static void mario_jump_weak_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(mario);

    if (mario->step_reached_at(parabola_top(mario->dhStep, mario->ground)))
    {
        HERO_ACT(mario, HERO_FALL);
    }

    if (mario->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY(mario, ONLY_ACTION, SPRITE_MARIO_HURT_BACKWARDS, ANIM_HOLD_LAST);
        effect_spawn_at(EFFECT_FALL_FLAT, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        self->state = mario_jump_weak_return;
    }
}

static void mario_jump_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->sprite->animDone)
    {
        HERO_GO_HOME(mario, 0x3CC);
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, 0x3CC);
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void mario_jump_good_hit(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *target = self->target;

    if (target->state == NULL && target->baseZ > 8 * ONE_PIXEL)
    {
        target->target = self;
        if (IN_PLAY(target))
            target->state = mario_jump_target_hit;
    }

    play_sound(SE_HIT, -1);
    mario->statusArg = 0;
    mario->statusExtra = Q8(1.0);

    s32 result = bro_attack_hit(mario, target, 0, 0,
                                HIT_MARIO | HIT_JUMP | HIT_SOLO | HIT_GRADE(SOLO_GOOD) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    mario->pos.count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(mario);
    else
        self->state = mario_jump_good_pause;
}

static void mario_jump_good_pause(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    if (mario->sprite->animDone)
    {
        mario->path_start(6);
        self->state = mario_jump_good_bounce;
    }
}

/* Mario jumps all the way back to his place. */
static void mario_jump_good_bounce(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_advance_flagged(mario);

    if (mario->arrived)
    {
        HERO_JUMP_TO(mario, mario->part->homeX / ONE_PIXEL, mario->part->homeY / ONE_PIXEL,
                     mario->part->homeZ / ONE_PIXEL, mario->baseZ / ONE_PIXEL + 22, 0x833);
        mario->timing &= 0xFFF;
        self->state = mario_jump_good_land;
    }
}

/* Luigi goes home as soon as Mario starts to fall. */
static void mario_jump_good_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(mario);

    if (mario->step_reached_at(parabola_top(mario->dhStep, mario->ground)))
    {
        HERO_ACT(mario, HERO_FALL);
        HERO_GO_HOME(luigi, 0x400);
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }

    if (mario->arrived)
    {
        HERO_ACT(mario, HERO_LAND);
        effect_spawn_at(EFFECT_LANDING, mario->pos.x / ONE_PIXEL, mario->pos.y / ONE_PIXEL,
                        mario->pos.z / ONE_PIXEL, mario);
        self->state = mario_jump_good_end;
    }
}

static void mario_jump_good_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (mario->sprite->animDone)
    {
        HERO_STAND_STILL(mario);
        self->state = NULL;
        self->drawGroup = 0;
    }
}

static void mario_jump_target_hit(Actor *self)
{
    self->dh = BODY_SPEED_Z_START;
    self->state = mario_jump_target_sink;
}

/* A target in the air sinks, ever slower, and an enemy it stands on with it; then it goes back to its
 * place. */
static void mario_jump_target_sink(Actor *self)
{
    Actor *target = self->target;

    self->dh += 0x26;

    if (self->dh < 0)
    {
        self->pos.z += self->dh;
        if (target->baseZ == target->pos.z)
            target->pos.z = target->baseZ + self->dh;

        return;
    }

    HERO_GO_HOME(self, 0x100);
    self->state = mario_jump_target_return;
}

static void mario_jump_target_return(Actor *self)
{
    path_step(self);

    if (self->arrived)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}
