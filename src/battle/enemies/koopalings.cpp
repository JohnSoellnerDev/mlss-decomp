/* Attacks of three Koopalings: Larry's tennis, Wendy's rings, and the whirl that carries the bros
 * along. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/koopalings.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* a Koopaling whirls around the bros */
enum WhirlWork
{
    WHIRL_LEVEL, /* row of gKoopalingWhirlSpeeds */
    WHIRL_CLOCKWISE,
    WHIRL_FLAGS = 3 /* WHIRL_* */
};

/* Larry, or the ball he plays */
enum TennisWork
{
    TENNIS_X, /* where he plays */
    TENNIS_Y,
    TENNIS_COUNT = 3 /* times he gathers fire at first, then strokes; of the ball: frames to the next smoke */
};

/* half of one of Wendy's rings */
enum WendyRingWork
{
    WENDY_RING_IN_FRONT = 3 /* the half in front of the bro */
};

enum WhirlAction
{
    KOOPALING_STARTS_TO_WHIRL = 9,
    KOOPALING_WHIRLS = 10,
    KOOPALING_STOPS_WHIRLING = 11,
    KOOPALING_WALKS_BACK = 12 /* after a hammer hit it */
};

enum WendyAction
{
    WENDY_WALKS = 10,
    WENDY_LIFTS_RINGS = 11,
    WENDY_THROWS_RINGS = 12,
    WENDY_GIVES_SIGNAL = 13
};

enum LarryAction
{
    LARRY_LIFTS_RACKET = 13,
    LARRY_HOLDS_RACKET = 14,
    LARRY_STARTS_STROKE = 15,
    LARRY_STRIKES = 16
};

enum WendyRingAction
{
    WENDY_RING_FLIES = 1,
    WENDY_RING_LIES = 2,
    WENDY_RING_WIDENS = 3,
    WENDY_RING_STAYS_WIDE = 4,
    WENDY_RING_CLOSES = 5,
    WENDY_RING_IS_SHUT = 6
};

/* Of SPRITE_MARIO_DOWN and SPRITE_LUIGI_DOWN */
#define BRO_TURNS_ROUND 1

enum KoopalingEffect
{
    EFFECT_LARRY_LOSES_RACKET = 0x1B45, /* an Actor.hitEffect: it flies out of his hand */
    EFFECT_TENNIS_BALL_SMOKE = 0x264C,
    EFFECT_WHIRL_STARTS = 0x2669, /* the map shakes, dust all around */
    EFFECT_DUST_LEFT = 0x2677,    /* of somebody who runs to the left */
    EFFECT_DUST_RIGHT = 0x2680,
    EFFECT_WHIRL_STOPS = 0x2689,

    EFFECT_WHIRL_CARRIES_BROS = 0x2697, /* white specks rise and circle */
    EFFECT_LARRY_GATHERS_FIRE = 0x2700,
    EFFECT_LARRY_SERVES = 0x270E,
    EFFECT_LARRY_STRIKES = 0x2716,
    EFFECT_WENDY_RING_BURSTS = 0x2764
};

#define SE_WENDY_THROWS 0x10E

/* Ellipse around the bros on which the Koopaling circles */
#define WHIRL_LEFT 25

#define WHIRL_RIGHT          48
#define WHIRL_Y              108
#define WHIRL_RADIUS_X       48
#define WHIRL_RADIUS_Y       36
#define WHIRL_LAPS           6
#define WHIRL_LAPS_WITH_BROS 2

/* work[WHIRL_FLAGS] */
#define WHIRL_BROS_REACTED 1

#define WHIRL_STANDS_UP 2

/* The Koopaling circles faster and faster, in 8.8 of 1/256 of a lap per frame. */
struct WhirlSpeeds
{
    u16 step[4];
};

WhirlSpeeds gKoopalingWhirlSpeeds[] = {
#include "data/battle/enemies/koopalings/gKoopalingWhirlSpeeds.inc"
};

/* laps in 1/256 after which the next speed begins */
u16 gKoopalingWhirlSpeedChanges[][4] = {
#include "data/battle/enemies/koopalings/gKoopalingWhirlSpeedChanges.inc"
};

/* one for each speed, 0: none */
u16 gKoopalingWhirlSounds[] = {
#include "data/battle/enemies/koopalings/gKoopalingWhirlSounds.inc"
};

/* by the number of strokes so far */
/* of hitting back, percent */
u16 gLarryTennisChances[] = {
#include "data/battle/enemies/koopalings/gLarryTennisChances.inc"
};

/* 8.8 pixels a frame */
u32 gTennisBallSpeeds[] = {
#include "data/battle/enemies/koopalings/gTennisBallSpeeds.inc"
};

/* 8.8 */
u16 gTennisBallSizes[] = {
#include "data/battle/enemies/koopalings/gTennisBallSizes.inc"
};

/* ActorPart.onceScale */
u32 gTennisBallDamage[] = {
#include "data/battle/enemies/koopalings/gTennisBallDamage.inc"
};

u16 gTennisBallShadows[] = {
#include "data/battle/enemies/koopalings/gTennisBallShadows.inc"
};

static void koopaling_whirl_arrive(Actor *obj);
static void koopaling_whirl_circle(Actor *obj);
static void koopaling_whirl_carry_bros(Actor *obj);
static void koopaling_whirl_move(Actor *obj);
static void koopaling_whirl_hide(Actor *obj);

static void larry_tennis_serve(Actor *obj);
static void larry_tennis_hit_back(Actor *obj);
static void tennis_ball_start(Actor *ball);
static s32 tennis_ball_on_hammer(Actor *ball, Actor *bro, s32 face);
static void wendy_ring_spawn(Actor *obj, Actor *bro, s16 dx, s16 dy, s16 dz, u16 shadow,
                             void (*state)(Actor *));
static bool wendy_ring_step_curve(Actor *obj);

static void koopaling_whirl_go_home(Actor *obj);
static void koopaling_whirl_come_out(Actor *obj);
static void koopaling_whirl_end(Actor *obj);
static s32 koopaling_whirl_on_touch(Actor *obj, Actor *partner, s32 face);
static s32 koopaling_whirl_on_hammer(Actor *obj, Actor *partner, s32 face);
static void koopaling_whirl_break_off(Actor *obj);
static void koopaling_whirl_break_off_end(Actor *obj);
static void koopaling_whirl_set_bros_state(void (*state)(Actor *obj));
static void koopaling_whirl_bro_is_hurt(Actor *obj);
static void koopaling_whirl_bro_is_carried(Actor *bro);
static void koopaling_whirl_bro_waits(Actor *obj);

static void larry_tennis_approach(Actor *obj);
static void larry_tennis_arrive(Actor *obj);
static void larry_tennis_start_fire(Actor *obj);
static void larry_tennis_follow_through(Actor *obj);
static void larry_tennis_get_ready(Actor *obj);
static void larry_tennis_miss(Actor *obj);
static void larry_tennis_go_home(Actor *obj);
static void larry_tennis_end(Actor *obj);

static void wendy_rings_approach(Actor *obj);
static void wendy_rings_wind_up(Actor *obj);
static void tennis_ball_fly(Actor *obj);
static void wendy_rings_give_signal(Actor *obj);
static void wendy_rings_signal_end(Actor *obj);
static void wendy_rings_go_home(Actor *obj);
static void wendy_rings_end(Actor *obj);

static void wendy_ring_start_behind(Actor *obj);
static void wendy_ring_start_front(Actor *obj);
static void wendy_ring_wait_for_others(Actor *obj);
static void wendy_ring_threaten(Actor *obj);
static void wendy_ring_rise(Actor *obj);
static void wendy_ring_close(Actor *obj);
static void wendy_ring_hurt(Actor *obj);

static void koopaling_whirl_approach(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->dx = WHIRL_RIGHT - WHIRL_LEFT;
        obj->dy = 0;
        path_set_end(obj, 96 - obj->dx / 2, WHIRL_Y, 0, 0x100);
        path_set_speed(obj, 0x300);

        sprite_set_action(obj, KOOPALING_WHIRLS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_WHIRL_STARTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = koopaling_whirl_arrive;
    }
}

/* ==========================================================================
 * The Koopaling's whirl
 * ========================================================================== */

static void koopaling_whirl_arrive(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = koopaling_whirl_on_touch;
        obj->handlers[CONTACT_HAMMER] = koopaling_whirl_on_hammer;

        obj->ground = 0;
        obj->dhStep =
            gKoopalingWhirlSpeeds[obj->work[WHIRL_LEVEL]].step[0] * (obj->work[WHIRL_CLOCKWISE] * 2 - 1);
        obj->dy = 0;
        obj->motionSpeed = 0;
        obj->timer = 0;
        obj->state = koopaling_whirl_circle;

        if (gKoopalingWhirlSounds[0] != 0)
            play_sound(gKoopalingWhirlSounds[0], -1);
    }
}

/* After the last lap it is too late for the hammer. dy is the number of the speed, motionSpeed counts the
 * frames until the next dust. */
static void koopaling_whirl_circle(Actor *obj)
{
    koopaling_whirl_move(obj);

    /* the speed changes at the angles of the table, one level after the other */
    if (obj->work[WHIRL_CLOCKWISE] != 0)
    {
        if (obj->dy <= 2)
        {
            if (obj->timer * FULL_SPIN + obj->ground >
                gKoopalingWhirlSpeedChanges[obj->work[WHIRL_LEVEL]][obj->dy] * ONE_PIXEL)
            {
                if (gKoopalingWhirlSounds[obj->dy] != 0)
                    sound_stop_song(gKoopalingWhirlSounds[obj->dy]);

                obj->dy++;
                if (gKoopalingWhirlSounds[obj->dy] != 0)
                    play_sound(gKoopalingWhirlSounds[obj->dy], -1);

                obj->dhStep = gKoopalingWhirlSpeeds[obj->work[WHIRL_LEVEL]].step[obj->dy] *
                              (obj->work[WHIRL_CLOCKWISE] * 2 - 1);
            }
        }
    }
    else
    {
        if (obj->dy <= 2)
        {
            if (obj->timer * FULL_SPIN - obj->ground >
                gKoopalingWhirlSpeedChanges[obj->work[WHIRL_LEVEL]][obj->dy] * ONE_PIXEL)
            {
                if (gKoopalingWhirlSounds[obj->dy] != 0)
                    sound_stop_song(gKoopalingWhirlSounds[obj->dy]);

                obj->dy++;
                if (gKoopalingWhirlSounds[obj->dy] != 0)
                    play_sound(gKoopalingWhirlSounds[obj->dy], -1);

                obj->dhStep = gKoopalingWhirlSpeeds[obj->work[WHIRL_LEVEL]].step[obj->dy] *
                              (obj->work[WHIRL_CLOCKWISE] * 2 - 1);
            }
        }
    }

    if (obj->ground >= FULL_SPIN || obj->ground <= -FULL_SPIN)
    {
        obj->ground %= FULL_SPIN;

        /* after the last lap, the bros are carried along */
        if (++obj->timer >= WHIRL_LAPS)
        {
            effect_spawn_at(EFFECT_WHIRL_CARRIES_BROS, obj->dx / 2 + WHIRL_LEFT, WHIRL_Y, 0, NULL);
            contact_list_remove(obj);
            obj->work[WHIRL_FLAGS] = 0;
            obj->timer = 0;
            obj->dhStep = (obj->work[WHIRL_CLOCKWISE] * 2 - 1) * 0x300;

            /* the bros cannot dodge while they are carried */
            gWorld->canDodge = 0;
            obj->state = koopaling_whirl_carry_bros;
            play_sound(SE_SPIN, -1);
        }
    }

    if (obj->motionSpeed == 0)
    {
        effect_spawn_at(((obj->ground / 256) & 0xFF) < 128 ? EFFECT_DUST_LEFT : EFFECT_DUST_RIGHT,
                        obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
        obj->motionSpeed = 4;
    }

    obj->motionSpeed--;
}

/* The Koopaling carries the bros around in its whirl; after enough laps, it goes home. */
static void koopaling_whirl_carry_bros(Actor *obj)
{
    koopaling_whirl_move(obj);

    if (obj->ground >= FULL_SPIN || obj->ground <= -FULL_SPIN)
    {
        obj->ground %= FULL_SPIN;
        if (++obj->timer >= WHIRL_LAPS_WITH_BROS)
            obj->state = koopaling_whirl_go_home;
        if (gKoopalingWhirlSounds[obj->dy] != 0)
            sound_stop_song(gKoopalingWhirlSounds[obj->dy]);
    }

    /* the bros get their carried state once */
    if (obj->work[WHIRL_FLAGS] == 0)
    {
        koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_carried);
        obj->work[WHIRL_FLAGS] = WHIRL_BROS_REACTED;
    }

    if (obj->motionSpeed == 0)
    {
        effect_spawn_at(((obj->ground / 256) & 0xFF) < 128 ? EFFECT_DUST_LEFT : EFFECT_DUST_RIGHT,
                        obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
        obj->motionSpeed = 6;
    }

    obj->motionSpeed--;
}

/* The middle of the ellipse goes to and fro between the bros as well. */
static void koopaling_whirl_move(Actor *obj)
{
    s32 angle = (obj->ground / 256) & 0xFF;
    s32 centerX = (angle - 64) & 0xFF;

    if (centerX < 128)
        centerX = (obj->dx * (centerX & 0xFF)) / 128 + WHIRL_LEFT;
    else
        centerX = WHIRL_RIGHT - (obj->dx * ((centerX - 128) & 0xFF)) / 128;

    obj->pos.x = gCosineTable[angle & 0xFF] / 64 * WHIRL_RADIUS_X + centerX * ONE_PIXEL;
    obj->pos.y = gSineTable[angle & 0xFF] / 64 * WHIRL_RADIUS_Y + WHIRL_Y * ONE_PIXEL;
    obj->ground += obj->dhStep;
}

/* The Koopaling whirls like a top and circles the bros faster and faster until they are carried along; the
 * hammer stops it. */
bool koopaling_whirl_start(Actor *obj)
{
    obj->state = koopaling_whirl_hide;
    return true;
}

static void koopaling_whirl_hide(Actor *obj)
{
    sprite_set_action(obj, KOOPALING_STARTS_TO_WHIRL, SAME_SPRITE, 0);
    obj->state = koopaling_whirl_approach;
    play_sound(SE_ENEMY_FIRE, -1);
}

/* ==========================================================================
 * Larry's tennis: serve and hit back
 * ========================================================================== */

/* He gathers the fire for the ball he spits. */
static void larry_tennis_gather_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (--obj->work[TENNIS_COUNT] != 0)
        {
            if (obj->timer == 0)
            {
                effect_spawn_at(EFFECT_LARRY_GATHERS_FIRE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                                obj->baseZ / ONE_PIXEL, obj);
                obj->timer = 999;
            }

            obj->timer--;
        }
        else
        {
            sprite_set_action(obj, KOOPALING_DRAWS_BREATH, SAME_SPRITE, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
            obj->state = larry_tennis_serve;
        }
    }
}

/* Larry serves the tennis ball: once his animation is done, he spits it out and it flies. */
static void larry_tennis_serve(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, KOOPALING_SPITS_FIRE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        effect_spawn_at(EFFECT_LARRY_SERVES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        Actor *ball = actor_spawn_child(obj, SPRITE_KOOPALING_FIRE, NULL);

        /* Moves an object from where it appeared, in pixels. */
        ball->pos.x = ball->baseX -= 4 * ONE_PIXEL;
        ball->pos.y = ball->baseY += ONE_PIXEL;
        ball->pos.z = ball->baseZ += 20 * ONE_PIXEL;

        /* the ball has a shadow unless the table says no */
        if (gTennisBallShadows[obj->work[TENNIS_COUNT]] != 0)
            ball->shadow = gTennisBallShadows[obj->work[TENNIS_COUNT]] - 1;
        else
            ball->noShadow = 1;

        /* the ball can be hit back with the hammer */
        contact_list_add_enemy(ball);
        ball->handlers[CONTACT_HAMMER] = tennis_ball_on_hammer;
        ball->state = tennis_ball_start;
        obj->state = larry_tennis_follow_through;
        play_sound(SE_ENEMY_SHOOT, -1);
    }
}

/* Decides shortly before the ball arrives if he gets it (gLarryTennisChances). Without a ball he is done. */
static void larry_tennis_wait_for_ball(Actor *obj)
{
    Actor *ball = obj->child;

    if (ball == NULL)
    {
        obj->state = larry_tennis_go_home;
        return;
    }

    if (ball->baseX > ball->pos.x)
        return;

    /* still more than four frames to go */
    if (PATH_END - ball->progress > ball->motionStart * ball->motionSpeed / 256 * 4)
        return;

    if (rand_below(100, mt19937_next()) < gLarryTennisChances[obj->work[TENNIS_COUNT]])
    {
        sprite_set_action(obj, LARRY_STARTS_STROKE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = larry_tennis_hit_back;
        obj->work[TENNIS_COUNT]++;
    }
    else
    {
        obj->state = larry_tennis_miss;
    }
}

/* Larry swings and hits the ball back; the ball then flies on as a tennis ball. */
static void larry_tennis_hit_back(Actor *obj)
{
    sprite_set_action(obj, LARRY_STRIKES, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    /* the ball is the one Larry holds, or a new one */
    Actor *ball = obj->child;
    if (ball == NULL)
    {
        ball = actor_spawn_child(obj, SPRITE_KOOPALING_FIRE, NULL);

        /* Moves an object from where it appeared, in pixels. */
        ball->pos.x = ball->baseX += 4 * ONE_PIXEL;
        ball->pos.y = ball->baseY += ONE_PIXEL;
        ball->pos.z = ball->baseZ += 40 * ONE_PIXEL;

        if (gTennisBallShadows[obj->work[TENNIS_COUNT]] != 0)
            ball->shadow = gTennisBallShadows[obj->work[TENNIS_COUNT]] - 1;
        else
            ball->noShadow = 1;
    }

    /* the ball can be hit with the hammer from now on */
    contact_list_add_enemy(ball);
    ball->handlers[CONTACT_HAMMER] = tennis_ball_on_hammer;
    effect_spawn_at(EFFECT_LARRY_STRIKES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);

    ball->state = tennis_ball_start;
    obj->state = larry_tennis_follow_through;
    play_sound(SE_SHOT_BOUNCES, -1);
}

static void tennis_ball_start(Actor *ball)
{
    ActorPart *bro = ball->target->part;
    u32 stroke = ball->part->body.work[TENNIS_COUNT];

    path_set_end(ball, bro->homeX / ONE_PIXEL - 8, bro->homeY / ONE_PIXEL, bro->homeZ / ONE_PIXEL + 16, -1);
    path_set_jump(ball, gTennisBallSpeeds[stroke], 80);
    ball->part->onceScale = gTennisBallDamage[stroke];
    ball->sprite->scaleX = ball->sprite->scaleY = gTennisBallSizes[stroke];
    ball->sprite->flipX = 1;
    ball->work[TENNIS_COUNT] = 0;
    ball->state = tennis_ball_fly;
}

/* It flies back to Larry. */
static s32 tennis_ball_on_hammer(Actor *ball, Actor *bro, s32 face)
{
    u32 result;

    result = hammer_contact_check(ball, bro, face);
    if (result == CONTACT_PARRIED)
    {
        Actor *larry = &ball->part->body;

        path_set_end(ball, larry->baseX / ONE_PIXEL + 4, larry->baseY / ONE_PIXEL + 1,
                     larry->baseZ / ONE_PIXEL + 40, -1);
        path_set_jump(ball, gTennisBallSpeeds[larry->work[TENNIS_COUNT]], 80);
        effect_spawn_at(EFFECT_SHOT_RETURNED, bro->baseX / ONE_PIXEL, bro->baseY / ONE_PIXEL,
                        bro->baseZ / ONE_PIXEL, bro);

        ball->sprite->flipX = 0;
        ball->work[TENNIS_COUNT] = 0;
        ball->state = tennis_ball_fly;
    }

    return result;
}

/* ==========================================================================
 * Wendy's rings: throwing and flying
 * ========================================================================== */

/* When there are two rings, one flies in front of the bros and one behind them. */
static void wendy_rings_throw(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, WENDY_THROWS_RINGS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        ActorPart *mario = gWorld->heroes[PARTY_MARIO];
        ActorPart *luigi = gWorld->heroes[PARTY_LUIGI];

        if (mario->body.side == SIDE_HERO)
        {
            if (luigi->body.side == SIDE_HERO)
            {
                wendy_ring_spawn(obj, &mario->body, -8, -2, 10, 2, wendy_ring_start_behind);
                wendy_ring_spawn(obj, &luigi->body, 8, 2, 10, 2, wendy_ring_start_front);
            }
            else
            {
                wendy_ring_spawn(obj, &mario->body, 8, 2, 10, 2, wendy_ring_start_front);
            }
        }
        else
        {
            wendy_ring_spawn(obj, &luigi->body, -8, -2, 10, 2, wendy_ring_start_behind);
        }

        obj->timer = 0;
        obj->state = wendy_rings_give_signal;
        play_sound(SE_WENDY_THROWS, -1);
    }
}

/* Wendy's ring flies round the bro, in front of him or behind him; when its way is done, it lies down. */
static void wendy_ring_fly(Actor *obj)
{
    s32 depth;

    /* the throw ends: the ring flies, and it can hurt on a jump */
    if (obj->sprite->endMode == ANIM_HOLD_LAST && obj->sprite->animDone)
    {
        sprite_set_action(obj, WENDY_RING_FLIES, SAME_SPRITE, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = enemy_attack_hit;
    }

    /* the ring is drawn just in front of or just behind the bro */
    s32 broDepth = obj->target->drawDepth;

    if (obj->work[WENDY_RING_IN_FRONT] != 0)
        depth = broDepth - 2;
    else
        depth = broDepth + 2;

    obj->drawDepth = depth;

    /* the ring follows its curve; when the curve is done, it lies on the ground */
    if (!wendy_ring_step_curve(obj))
    {
        sprite_set_action(obj, WENDY_RING_LIES, SAME_SPRITE, 0);
        contact_list_remove(obj);
        obj->part->enemyState--;
        obj->state = wendy_ring_wait_for_others;
    }
}

/* Wendy's timer is 0 while the rings are not ready, 1 when they are, 2 after her signal. */
static void wendy_ring_wait_for_wendy(Actor *obj)
{
    if (obj->part->body.timer == 1)
        return;

    if (obj->part->body.timer == 0)
    {
        obj->timer--;
        if (obj->timer == 0)
            obj->part->body.timer = 1;
    }
    else
    {
        sprite_set_action(obj, WENDY_RING_WIDENS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = wendy_ring_threaten;
        play_sound(SE_WIND_UP, -1);
    }
}

/* A ring has a half behind the bro and one in front of him. ActorPart.enemyState counts the halves that are
 * still flying. */
static void wendy_ring_spawn(Actor *obj, Actor *bro, s16 dx, s16 dy, s16 dz, u16 shadow,
                             void (*state)(Actor *))
{
    Actor *front = actor_spawn_child(obj, SPRITE_WENDY_RING_FRONT, NULL);
    Actor *back = actor_spawn_child(obj, SPRITE_WENDY_RING_BACK, NULL);

    /* both halves start from the same place, offset by dx, dy and dz */
    back->pos.x = front->pos.x = back->baseX = front->baseX += dx * ONE_PIXEL;
    back->pos.y = front->pos.y = back->baseY = front->baseY += dy * ONE_PIXEL;
    back->pos.z = front->pos.z = back->baseZ = front->baseZ += dz * ONE_PIXEL;

    front->target = bro;
    back->target = bro;
    Sprite *backSprite = back->sprite;
    front->sprite->endMode = ANIM_HOLD_LAST;
    backSprite->endMode = ANIM_HOLD_LAST;

    front->state = state;
    back->state = state;
    back->drawDepth = obj->drawDepth + 1;
    front->drawDepth = obj->drawDepth - 1;

    /* the back half is behind the bro, the front half in front */
    back->work[WENDY_RING_IN_FRONT] = 0;
    front->work[WENDY_RING_IN_FRONT] = 1;
    obj->part->enemyState += 2;

    if (shadow != 0)
        back->shadow = shadow - 1;
    else
        back->noShadow = 1;

    /* the back half casts no shadow, whatever was set above */
    back->noShadow = 1;
}

/* path_set_jump on the ground: y goes up to `peak` on its way, not the height. */
static void wendy_ring_set_curve(Actor *obj, u32 speed, s32 peak)
{
    s32 toPeak;
    s32 fromPeak;
    s32 x = (s16)obj->targetY * ONE_PIXEL;
    s32 y = (s16)(obj->targetY >> 16) * ONE_PIXEL;

    peak = obj->arcHeight = arc_through_peak(&toPeak, &fromPeak, x, y, peak * ONE_PIXEL);

    /* The way along an axis from one end of the path to the other */
    s32 toX = obj->targetX >> 16;
    s16 fromX = obj->targetX;
    s32 spanX = toX - fromX;
    s32 toZ = obj->targetZ >> 16;
    s16 fromZ = obj->targetZ;
    s32 spanZ = toZ - fromZ;

    s32 spanY = DIV(((toPeak * (peak - (s16)obj->targetY)) / 64) * toPeak, fromPeak * (fromPeak / 64));
    s32 len = gSqrt(spanX * spanX + spanY * spanY + spanZ * spanZ);
    obj->motionStart = len != 0 ? DIV(speed * 64 + len / 2, len) : PATH_END;
    obj->arrived = 0;
    obj->dhStep = toPeak;
    obj->ground = fromPeak;
}

/* path_step for such a curve. */
static bool wendy_ring_step_curve(Actor *obj)
{
    s32 progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = progress;

    if (progress < PATH_END)
    {
        obj->pos.x = ((obj->targetX >> 16) * progress + (s16)obj->targetX * (PATH_END - progress)) / 64;
        obj->pos.z = ((obj->targetZ >> 16) * progress + (s16)obj->targetZ * (PATH_END - progress)) / 64;

        if (obj->ground == 0)
        {
            obj->pos.y = ((obj->targetY >> 16) * progress + (s16)obj->targetY * (PATH_END - progress)) / 64;
        }
        else
        {
            obj->pos.y = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight * ONE_PIXEL);
        }

        return true;
    }

    obj->pos.x = (obj->targetX >> 16) * ONE_PIXEL;
    obj->pos.y = (obj->targetY >> 16) * ONE_PIXEL;
    obj->pos.z = (obj->targetZ >> 16) * ONE_PIXEL;
    obj->arrived = 1;
    return false;
}

/* Larry plays tennis with the bro, who has to hit the ball back with the hammer. The ball gets faster and
 * stronger with every stroke, until one of them misses it. */
bool larry_tennis_start(Actor *obj)
{
    /* Step handler: hands the object over to larry_tennis_approach at normal speed (0x100). */
    obj->state = larry_tennis_approach;
    obj->motionSpeed = 0x100;
    return true;
}

/* Wendy throws a ring around each bro. When she gives the signal they close, and the bros have to jump out
 * of them. */
bool wendy_rings_start(Actor *obj)
{
    obj->state = wendy_rings_approach;
    obj->part->enemyState = 0;
    return true;
}

/* ==========================================================================
 * The whirl: going home and the bros
 * ========================================================================== */

static void koopaling_whirl_go_home(Actor *obj)
{
    path_set_end(obj, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                 obj->part->homeZ / ONE_PIXEL, 0x100);
    path_set_speed(obj, 0x300);
    obj->work[WHIRL_FLAGS] = 0;
    obj->state = koopaling_whirl_come_out;
}

static void koopaling_whirl_come_out(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, KOOPALING_STOPS_WHIRLING, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        if (gWorld->blockingTasks == NULL && obj->work[WHIRL_FLAGS] == 0)
        {
            koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_hurt);
            obj->work[WHIRL_FLAGS] = WHIRL_BROS_REACTED;
        }

        effect_spawn_at(EFFECT_WHIRL_STOPS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = koopaling_whirl_end;
    }
}

/* Waits for the bros to be free, to hurt them, and for its own animation. */
static void koopaling_whirl_end(Actor *obj)
{
    if (gWorld->blockingTasks == NULL && !(obj->work[WHIRL_FLAGS] & WHIRL_BROS_REACTED))
    {
        koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_hurt);
        obj->work[WHIRL_FLAGS] |= WHIRL_BROS_REACTED;
    }

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->work[WHIRL_FLAGS] |= WHIRL_STANDS_UP;
    }

    if (obj->work[WHIRL_FLAGS] >= (WHIRL_BROS_REACTED | WHIRL_STANDS_UP))
        obj->state = NULL;
}

/* It does not hurt anybody yet. */
static s32 koopaling_whirl_on_touch(Actor *obj, Actor *partner, s32 face)
{
    return 0;
}

static s32 koopaling_whirl_on_hammer(Actor *obj, Actor *partner, s32 face)
{
    s32 hit = enemy_hit_by_hammer(obj, partner, face);

    if (hit != 0)
        return hit;

    obj->state = koopaling_whirl_break_off;
    return CONTACT_PARRIED;
}

static void koopaling_whirl_break_off(Actor *obj)
{
    path_set_end(obj, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                 obj->part->homeZ / ONE_PIXEL, 0x100);
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, KOOPALING_WALKS_BACK, SAME_SPRITE, 0);
    obj->state = koopaling_whirl_break_off_end;
}

static void koopaling_whirl_break_off_end(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

/* Gives the bros that are still in the battle a state. */
static void koopaling_whirl_set_bros_state(void (*state)(Actor *obj))
{
    ActorPart *bro = gWorld->heroes[PARTY_MARIO];

    if (bro->body.side == SIDE_HERO)
        bro->body.state = state;

    bro = gWorld->heroes[PARTY_LUIGI];
    if (bro != NULL && bro->body.side == SIDE_HERO)
        bro->body.state = state;
}

/* State of a bro when the Koopaling is back in its place. */
static void koopaling_whirl_bro_is_hurt(Actor *obj)
{
    sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
    obj->state = NULL;
    enemy_attack_hit(&gWorld->slots[0]->body, obj, FACE_UNKNOWN);
}

/* State of a bro: he turns round and round. */
static void koopaling_whirl_bro_is_carried(Actor *bro)
{
    if (-bro->part->id != -PART_ID_MARIO)
        sprite_set_action(bro, BRO_TURNS_ROUND, SPRITE_LUIGI_DOWN, 0);
    else
        sprite_set_action(bro, BRO_TURNS_ROUND, SPRITE_MARIO_DOWN, 0);

    bro->state = koopaling_whirl_bro_waits;
}

static void koopaling_whirl_bro_waits(Actor *obj) {}

static void larry_tennis_approach(Actor *obj)
{
    path_set_end(obj, obj->work[TENNIS_X], obj->work[TENNIS_Y], 0, 0x100);
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, KOOPALING_WALKS, SAME_SPRITE, 0);
    obj->state = larry_tennis_arrive;
    play_sound(SE_ENEMY_WALK, -1);
}

static void larry_tennis_arrive(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, KOOPALING_STANDS_STILL, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = larry_tennis_start_fire;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

static void larry_tennis_start_fire(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, KOOPALING_GATHERS_FIRE, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_LARRY_GATHERS_FIRE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 0;
        obj->work[TENNIS_COUNT] = 4;
        obj->state = larry_tennis_gather_fire;
        play_sound(SE_SPIN, -1);
    }
}

static void larry_tennis_follow_through(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LARRY_LIFTS_RACKET, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = larry_tennis_get_ready;
    }
}

static void larry_tennis_get_ready(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LARRY_HOLDS_RACKET, SAME_SPRITE, 0);
        obj->state = larry_tennis_wait_for_ball;
    }
}

/* The ball hits him. */
static void larry_tennis_miss(Actor *obj)
{
    if (obj->child == NULL)
    {
        bro_attack_hit(obj->target, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                       (obj->target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);
        obj->hitEffect = EFFECT_LARRY_LOSES_RACKET;
        obj->state = larry_tennis_go_home;
        play_sound(SE_SHOT_BURST, -1);
    }
}

static void larry_tennis_go_home(Actor *obj)
{
    if (gWorld->blockingTasks == NULL)
    {
        path_set_end(obj, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                     obj->part->homeZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, 0x400);
        sprite_set_action(obj, KOOPALING_WALKS, SAME_SPRITE, 0);
        obj->state = larry_tennis_end;
        play_sound(SE_ENEMY_WALK, -1);
    }
}

static void larry_tennis_end(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

/* ==========================================================================
 * Wendy's rings: signal and end
 * ========================================================================== */

static void wendy_rings_approach(Actor *obj)
{
    path_set_end(obj, 138, 108, 0, 0x100);
    path_set_speed(obj, 0x380);
    sprite_set_action(obj, WENDY_WALKS, SAME_SPRITE, 0);
    obj->state = wendy_rings_wind_up;
    play_sound(SE_ENEMY_WALK, -1);
}

static void wendy_rings_wind_up(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, WENDY_LIFTS_RINGS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = wendy_rings_throw;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

/* Leaves sparks behind. */
static void tennis_ball_fly(Actor *obj)
{
    if (obj->work[TENNIS_COUNT] == 0)
    {
        effect_spawn_at(EFFECT_TENNIS_BALL_SMOKE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL - 1,
                        obj->baseZ / ONE_PIXEL - 1, obj);
        obj->work[TENNIS_COUNT] = 4;
    }

    obj->work[TENNIS_COUNT]--;
    path_step(obj);

    if (obj->arrived)
    {
        actor_release(obj);
        obj->state = NULL;
    }
}

static void wendy_rings_give_signal(Actor *obj)
{
    if (obj->timer != 0)
    {
        sprite_set_action(obj, WENDY_GIVES_SIGNAL, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = wendy_rings_signal_end;
    }
}

static void wendy_rings_signal_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->timer++;
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = wendy_rings_go_home;
    }
}

/* Waits until all rings are gone. */
static void wendy_rings_go_home(Actor *obj)
{
    if (obj->child == NULL)
    {
        path_set_end(obj, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                     obj->part->homeZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, 0x400);
        sprite_set_action(obj, WENDY_WALKS, SAME_SPRITE, 0);
        obj->state = wendy_rings_end;
        play_sound(SE_ENEMY_WALK, -1);
    }
}

static void wendy_rings_end(Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

static void wendy_ring_start_behind(Actor *obj)
{
    path_set_end(obj, obj->target->part->homeX / ONE_PIXEL, obj->target->part->homeY / ONE_PIXEL,
                 obj->baseZ / ONE_PIXEL, 0x100);
    wendy_ring_set_curve(obj, 0x280, 60);
    obj->state = wendy_ring_fly;
}

static void wendy_ring_start_front(Actor *obj)
{
    path_set_end(obj, obj->target->part->homeX / ONE_PIXEL, obj->target->part->homeY / ONE_PIXEL,
                 obj->baseZ / ONE_PIXEL, 0x100);
    wendy_ring_set_curve(obj, 896, 164);
    obj->state = wendy_ring_fly;
}

static void wendy_ring_wait_for_others(Actor *obj)
{
    if (obj->part->enemyState == 0)
    {
        obj->timer = 16;
        obj->state = wendy_ring_wait_for_wendy;
    }
}

static void wendy_ring_threaten(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, WENDY_RING_STAYS_WIDE, SAME_SPRITE, 0);
        obj->timer = 32;
        obj->state = wendy_ring_rise;
    }
}

static void wendy_ring_rise(Actor *obj)
{
    obj->timer--;

    if (obj->timer == 0)
    {
        sprite_set_action(obj, WENDY_RING_CLOSES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = wendy_ring_close;
        play_sound(SE_COMES_DOWN, -1);
    }
}

/* A bro who is down is not hit. */
static void wendy_ring_close(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, WENDY_RING_IS_SHUT, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        Actor *bro = obj->target;
        bro->hurt = bro->part->hp == 0;
        obj->state = wendy_ring_hurt;
    }
}

/* Hits the bro unless he is above it. */
static void wendy_ring_hurt(Actor *obj)
{
    Actor *target = obj->target;

    if (!target->hurt && target->baseZ <= obj->baseZ)
        enemy_attack_hit(obj, target, FACE_UNKNOWN);

    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_WENDY_RING_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_release(obj);
        play_sound(SE_WIND_UP, -1);
        play_sound(SE_COMES_DOWN, -1);
    }
}
