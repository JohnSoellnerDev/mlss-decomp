/* The solo jump of Luigi (gLuigiSoloAttacks[0]). A press just before the landing makes the hit a good one. He
 * takes a longer and slower run-up than Mario and jumps higher; mario_jump.cpp has the list. */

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

static void luigi_jump_step_forward(Actor *self);
static void luigi_jump_arrive(Actor *self);
static void luigi_jump_wind_up(Actor *self);
static void luigi_jump_leap(Actor *self);
static void luigi_jump_fly(Actor *self);
static void luigi_jump_weak_pause(Actor *self);
static void luigi_jump_weak_bounce(Actor *self);
static void luigi_jump_weak_land(Actor *self);
static void luigi_jump_weak_return(Actor *self);

static void luigi_jump_good_hit(Actor *self);
static void luigi_jump_good_pause(Actor *self);
static void luigi_jump_good_bounce(Actor *self);
static void luigi_jump_good_land(Actor *self);
static void luigi_jump_good_end(Actor *self);
static void luigi_jump_target_hit(Actor *self);
static void luigi_jump_target_sink(Actor *self);
static void luigi_jump_target_return(Actor *self);

bool luigi_jump_start(Actor *self)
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
    self->state = luigi_jump_step_forward;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return true;
}

static void luigi_jump_step_forward(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->part->status & STATUS_HEAVY)
    {
        self->motionSpeed = Q8(1.6);
        self->sprite->animSpeed = 160 * 16 / 100;
    }

    if (self->part->status & STATUS_LIGHT)
    {
        self->motionSpeed = Q8(0.4);
        self->sprite->animSpeed = 40 * 16 / 100;
    }

    effect_spawn_at(EFFECT_JUMP_PUFF, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                    luigi->pos.z / ONE_PIXEL, luigi);
    HERO_GO_TO(luigi, luigi->part->homeX / ONE_PIXEL + 35, luigi->part->homeY / ONE_PIXEL,
               luigi->part->homeZ / ONE_PIXEL, Q8(2.0));
    HERO_WALK(luigi);
    self->state = luigi_jump_arrive;
}

static void luigi_jump_arrive(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->arrived)
    {
        luigi->path_start(2);
        self->state = luigi_jump_wind_up;
    }
}

static void luigi_jump_wind_up(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_ACT(luigi, HERO_WIND_UP);
        self->state = luigi_jump_leap;
    }
}

static void luigi_jump_leap(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        play_sound(SE_BRO_JUMP, -1);

        if (IN_PLAY(luigi))
        {
            path_set_end(luigi, target->aim_x(), target->aim_y(), target->aim_z(), -1);
            luigi->jump_over(target, 42);
            path_set_jump_speed(luigi, Q8(6.5));
        }

        HERO_ACT(luigi, HERO_JUMP);
        luigi->timing &= 0xFFF;
        self->state = luigi_jump_fly;
    }
}

/* Luigi jumps on the target: a press of B in time makes a good stomp, otherwise he lands a weak one. */
static void luigi_jump_fly(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    s32 pressStart = PATH_END;
    s32 pathEnd = PATH_END;

    path_step(luigi);
    s32 perFrame = luigi->motionStart;
    pressStart += perFrame * -8;
    s32 pressEnd = perFrame * 4 + pathEnd;
    if (luigi->progress < pressEnd)
        luigi->arrived = 0;

    if (luigi->timing >> 12 == TIMING_PENDING)
    {
        if (luigi->step_in_window(pressStart, pressEnd) && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON))
        {
            luigi->timing &= 0xFFF;
            luigi->timing |= TIMING_HIT << 12;
        }

        if (luigi->timing >> 12 == TIMING_PENDING)
        {
            if (luigi->step_reached(pressEnd))
            {
                gWorld->pressDone |= B_BUTTON;
                luigi->timing &= 0xFFF;
                luigi->timing |= TIMING_MISSED << 12;
            }
            else if (luigi->progress <= pressEnd &&
                     ((gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) ||
                      (gSys.keys[KEY_SLOT_GAME].pressed & (A_BUTTON | B_BUTTON))))
            {
                gWorld->pressDone |= B_BUTTON;

                if ((gWorld->pressOpen & ~B_BUTTON) == 0)
                {
                    luigi->timing &= 0xFFF;
                    luigi->timing |= TIMING_MISSED << 12;
                }
            }
        }
    }

    s32 timing = luigi->timing >> 12;

    /* a good press: the good hit starts */
    if (timing != TIMING_PENDING && luigi->step_in_window(pathEnd, pressEnd) && timing > TIMING_MISSED)
    {
        luigi->timing &= 0xFFF;
        self->state = luigi_jump_good_hit;
        self->state(self);
        return;
    }

    /* at the top of the jump Luigi starts to fall */
    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)) && IN_PLAY(luigi))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->step_reached(pressStart))
        battle_raise_events(BATTLE_EVENT_CUE);

    if (luigi->step_reached(PATH_END))
    {
        /* the stomp picture plays when the path ends */
        HERO_PLAY(luigi, HERO_STOMP, SPRITE_LUIGI, ANIM_HOLD_LAST);

        if (target->baseZ > 8 * ONE_PIXEL)
        {
            target->target = self;
            if (IN_PLAY(target))
                target->state = luigi_jump_target_hit;
        }
    }

    if (!luigi->arrived)
        return;

    /* the stomp lands: the sound, and the hit on the target */
    play_sound(SE_STOMP, -1);
    luigi->statusArg = 0;
    luigi->statusExtra = Q8(1.0);

    s32 result = bro_attack_hit(luigi, target, 0, 0,
                                HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_GRADE(SOLO_WEAK) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->pos.count++;

    /* Luigi lands on spikes: he goes back home */
    if (result == ATTACK_ON_SPIKES)
        hero_start_return(luigi);
    else
        self->state = luigi_jump_weak_pause;
}

static void luigi_jump_weak_pause(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(0);
        self->state = luigi_jump_weak_bounce;
    }
}

static void luigi_jump_weak_bounce(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_JUMP_TO(luigi, luigi->aim_x() - 56, luigi->aim_y(), 0, luigi->baseZ / ONE_PIXEL + 16, Q8(6.0));
        luigi->timing &= 0xFFF;
        self->state = luigi_jump_weak_land;
    }
}

static void luigi_jump_weak_land(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)) && IN_PLAY(luigi))
    {
        if (luigi->part->id == PART_ID_MARIO)
            sprite_set_action(luigi, HERO_FALL, SPRITE_MARIO, 0);
        else
            sprite_set_action(luigi, HERO_FALL, SPRITE_LUIGI, 0);

        luigi->sprite->endMode = ANIM_HOLD_LAST;
    }

    if (luigi->arrived)
    {
        play_sound(SE_FALL_FLAT, -1);
        HERO_PLAY(luigi, ONLY_ACTION, SPRITE_LUIGI_HURT_BACKWARDS, ANIM_HOLD_LAST);
        effect_spawn_at(EFFECT_FALL_FLAT, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        self->state = luigi_jump_weak_return;
    }
}

static void luigi_jump_weak_return(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        HERO_GO_HOME(mario, Q8(3.6));
        HERO_WALK(mario);
        mario->walk_to_end();

        HERO_GO_HOME(luigi, Q8(3.6));
        HERO_WALK(luigi);
        luigi->walk_to_end();
    }
}

static void luigi_jump_good_hit(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (target->state == NULL && target->baseZ > 8 * ONE_PIXEL)
    {
        target->target = self;
        if (IN_PLAY(target))
            target->state = luigi_jump_target_hit;
    }

    play_sound(SE_HIT, -1);
    luigi->statusArg = 0;
    luigi->statusExtra = Q8(1.0);

    s32 result = bro_attack_hit(luigi, target, 0, 0,
                                HIT_LUIGI | HIT_JUMP | HIT_SOLO | HIT_GRADE(SOLO_GOOD) | HIT_AS_JUMP |
                                    HIT_REACHES | HIT_LANDS_ON | HIT_POPUP_ON_BODY);
    luigi->pos.count++;

    if (result == ATTACK_ON_SPIKES)
        hero_start_return(luigi);
    else
        self->state = luigi_jump_good_pause;
}

static void luigi_jump_good_pause(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (luigi->sprite->animDone)
    {
        luigi->path_start(6);
        self->state = luigi_jump_good_bounce;
    }
}

static void luigi_jump_good_bounce(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(luigi);

    if (luigi->arrived)
    {
        HERO_JUMP_TO(luigi, luigi->part->homeX / ONE_PIXEL, luigi->part->homeY / ONE_PIXEL,
                     luigi->part->homeZ / ONE_PIXEL, luigi->baseZ / ONE_PIXEL + 26, Q8(8.5));
        luigi->timing &= 0xFFF;
        self->state = luigi_jump_good_land;
    }
}

static void luigi_jump_good_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);

    if (luigi->step_reached_at(parabola_top(luigi->dhStep, luigi->ground)))
    {
        HERO_ACT(luigi, HERO_FALL);
        HERO_GO_HOME(mario, Q8(4.0));
        HERO_WALK(mario);
        mario->walk_to_end();
    }

    if (luigi->arrived)
    {
        HERO_ACT(luigi, HERO_LAND);
        effect_spawn_at(EFFECT_LANDING, luigi->pos.x / ONE_PIXEL, luigi->pos.y / ONE_PIXEL,
                        luigi->pos.z / ONE_PIXEL, luigi);
        self->state = luigi_jump_good_end;
    }
}

static void luigi_jump_good_end(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;

    if (luigi->sprite->animDone)
    {
        HERO_STAND_STILL(luigi);
        self->state = NULL;
        self->drawGroup = 0;
    }
}

static void luigi_jump_target_hit(Actor *self)
{
    self->dh = Q8(-1.7);
    self->state = luigi_jump_target_sink;
}

static void luigi_jump_target_sink(Actor *self)
{
    Actor *target = self->target;

    self->dh += Q8(0.15);

    if (self->dh < 0)
    {
        self->pos.z += self->dh;
        if (target->baseZ == target->pos.z)
            target->pos.z = target->baseZ + self->dh;

        return;
    }

    HERO_GO_HOME(self, Q8(1.0));
    self->state = luigi_jump_target_return;
}

static void luigi_jump_target_return(Actor *self)
{
    path_step(self);

    if (self->arrived)
    {
        self->state = NULL;
        self->drawGroup = 0;
    }
}
