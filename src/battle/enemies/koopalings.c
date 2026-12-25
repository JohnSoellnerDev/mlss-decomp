/* Attacks of three Koopalings: Larry's tennis, Wendy's rings, and the whirl that carries the bros
 * along. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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

/* The ball gets smaller or bigger with every stroke; an entry is 1 + the shadow, or 0 for none. */
#define BALL_SHADOW(ball, stroke)                                      \
    {                                                                  \
        if (gTennisBallShadows[stroke] != 0)                           \
            (ball)->showFlags.shadow = gTennisBallShadows[stroke] - 1; \
        else                                                           \
            (ball)->flags.noShadow = 1;                                \
    }

/* The way along an axis from one end of the path to the other */
#define PATH_SPAN(span, target)     \
    {                               \
        s32 ends = target;          \
        s32 to = PATH_TO(ends);     \
        s16 from = PATH_FROM(ends); \
                                    \
        span = to - from;           \
    }

/* Ellipse around the bros on which the Koopaling circles */
#define WHIRL_LEFT           25
#define WHIRL_RIGHT          48
#define WHIRL_Y              108
#define WHIRL_RADIUS_X       48
#define WHIRL_RADIUS_Y       36
#define WHIRL_LAPS           6
#define WHIRL_LAPS_WITH_BROS 2

/* ActorWork.whirl.flags */
#define WHIRL_BROS_REACTED 1
#define WHIRL_STANDS_UP    2

/* The Koopaling circles faster and faster, in 8.8 of 1/256 of a lap per frame. */
struct WhirlSpeeds
{
    u16 step[4];
};

extern const struct WhirlSpeeds gKoopalingWhirlSpeeds[];
extern const u16 gKoopalingWhirlSpeedChanges[][4]; /* laps in 1/256 after which the next speed begins */
extern const u16 gKoopalingWhirlSounds[];          /* one for each speed, 0: none */

/* by the number of strokes so far */
extern const u16 gLarryTennisChances[]; /* of hitting back, percent */
extern u32 gTennisBallSpeeds[];         /* 8.8 pixels a frame */
extern u16 gTennisBallSizes[];          /* 8.8 */
extern u32 gTennisBallDamage[];         /* ActorPart.onceScale */
extern u16 gTennisBallShadows[];

void koopaling_whirl_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->u.dx = WHIRL_RIGHT - WHIRL_LEFT;
        obj->dy = 0;
        path_set_end(obj, 96 - obj->u.dx / 2, WHIRL_Y, 0, FIXED(1));
        path_set_speed(obj, FIXED(3));
        PLAY(obj, KOOPALING_WHIRLS);
        effect_spawn_at(EFFECT_WHIRL_STARTS, BASE_PX(obj), obj);

        obj->state = koopaling_whirl_arrive;
    }
}

void koopaling_whirl_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = koopaling_whirl_on_touch;
        obj->handlers[CONTACT_HAMMER] = koopaling_whirl_on_hammer;

        obj->spinPos = 0;
        obj->dhStep =
            gKoopalingWhirlSpeeds[obj->work.whirl.level].step[0] * (obj->work.whirl.clockwise * 2 - 1);
        obj->dy = 0;
        obj->motionSpeed = 0;
        obj->timer = 0;
        obj->state = koopaling_whirl_circle;

        if (gKoopalingWhirlSounds[0] != 0)
            play_sound(gKoopalingWhirlSounds[0], -1);
    }
}

/* Goes on to the next speed after `way`, the laps so far in 1/0x10000. */
static inline void koopaling_whirl_change_speed(struct Actor *obj, s32 way)
{
    if (way > PIXELS(gKoopalingWhirlSpeedChanges[obj->work.whirl.level][obj->dy]))
    {
        if (gKoopalingWhirlSounds[obj->dy] != 0)
            sound_stop_song(gKoopalingWhirlSounds[obj->dy]);

        obj->dy++;
        if (gKoopalingWhirlSounds[obj->dy] != 0)
            play_sound(gKoopalingWhirlSounds[obj->dy], -1);
        obj->dhStep =
            gKoopalingWhirlSpeeds[obj->work.whirl.level].step[obj->dy] * (obj->work.whirl.clockwise * 2 - 1);
    }
}

/* After the last lap it is too late for the hammer. dy is the number of the speed, motionSpeed counts the
 * frames until the next dust. */
void koopaling_whirl_circle(struct Actor *obj)
{
    koopaling_whirl_move(obj);
    if (obj->work.whirl.clockwise != 0)
    {
        if (obj->dy <= 2)
            koopaling_whirl_change_speed(obj, obj->timer * FULL_SPIN + obj->spinPos);
    }
    else
    {
        if (obj->dy <= 2)
            koopaling_whirl_change_speed(obj, obj->timer * FULL_SPIN - obj->spinPos);
    }

    if (obj->spinPos >= FULL_SPIN || obj->spinPos <= -FULL_SPIN)
    {
        obj->spinPos %= FULL_SPIN;

        if (++obj->timer >= WHIRL_LAPS)
        {
            effect_spawn_at(EFFECT_WHIRL_CARRIES_BROS, obj->u.dx / 2 + WHIRL_LEFT, WHIRL_Y, 0, NULL);
            contact_list_remove(obj);
            obj->work.whirl.flags = 0;
            obj->timer = 0;
            obj->dhStep = (obj->work.whirl.clockwise * 2 - 1) * FIXED(3);
            gWorld->turnFlags.canDodge = 0;
            obj->state = koopaling_whirl_carry_bros;
            play_sound(SE_SPIN, -1);
        }
    }

    if (obj->motionSpeed == 0)
    {
        effect_spawn_at((SPIN_TO_ANGLE(obj->spinPos) & 0xFF) < 128 ? EFFECT_DUST_LEFT : EFFECT_DUST_RIGHT,
                        BASE_PX(obj), obj);
        obj->motionSpeed = 4;
    }

    obj->motionSpeed--;
}

void koopaling_whirl_carry_bros(struct Actor *obj)
{
    koopaling_whirl_move(obj);
    if (obj->spinPos >= FULL_SPIN || obj->spinPos <= -FULL_SPIN)
    {
        obj->spinPos %= FULL_SPIN;
        if (++obj->timer >= WHIRL_LAPS_WITH_BROS)
            obj->state = koopaling_whirl_go_home;
        if (gKoopalingWhirlSounds[obj->dy] != 0)
            sound_stop_song(gKoopalingWhirlSounds[obj->dy]);
    }

    if (obj->work.whirl.flags == 0)
    {
        koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_carried);
        obj->work.whirl.flags = WHIRL_BROS_REACTED;
    }

    if (obj->motionSpeed == 0)
    {
        effect_spawn_at((SPIN_TO_ANGLE(obj->spinPos) & 0xFF) < 128 ? EFFECT_DUST_LEFT : EFFECT_DUST_RIGHT,
                        BASE_PX(obj), obj);
        obj->motionSpeed = 6;
    }

    obj->motionSpeed--;
}

/* The middle of the ellipse goes to and fro between the bros as well. */
void koopaling_whirl_move(struct Actor *obj)
{
    s32 angle;
    s32 centerX;

    angle = SPIN_TO_ANGLE(obj->spinPos) & 0xFF;
    centerX = (angle - 64) & 0xFF;
    if (centerX < 128)
        centerX = (obj->u.dx * (centerX & 0xFF)) / 128 + WHIRL_LEFT;
    else
        centerX = WHIRL_RIGHT - (obj->u.dx * ((centerX - 128) & 0xFF)) / 128;

    obj->posX = COSINE(angle) * WHIRL_RADIUS_X + PIXELS(centerX);
    obj->posY = SINE(angle) * WHIRL_RADIUS_Y + PIXELS(WHIRL_Y);
    obj->spinPos += obj->dhStep;
}

/* He gathers the fire for the ball he spits. */
void larry_tennis_gather_fire(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->work.tennis.count != 0)
        {
            if (obj->timer == 0)
            {
                effect_spawn_at(EFFECT_LARRY_GATHERS_FIRE, BASE_PX(obj), obj);
                obj->timer = 999;
            }

            obj->timer--;
        }
        else
        {
            PLAY_ONCE(obj, KOOPALING_DRAWS_BREATH);
            obj->state = larry_tennis_serve;
        }
    }
}

void larry_tennis_serve(struct Actor *obj)
{
    struct Actor *ball;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, KOOPALING_SPITS_FIRE);
        effect_spawn_at(EFFECT_LARRY_SERVES, BASE_PX(obj), obj);

        ball = actor_spawn_child(obj, SPRITE_KOOPALING_FIRE, NULL);
        MOVE_BY(ball, -4, 1, 20);
        BALL_SHADOW(ball, obj->work.tennis.count);

        contact_list_add_enemy(ball);
        ball->handlers[CONTACT_HAMMER] = tennis_ball_on_hammer;
        ball->state = tennis_ball_start;
        obj->state = larry_tennis_follow_through;
        play_sound(SE_ENEMY_SHOOT, -1);
    }
}

/* Decides shortly before the ball arrives if he gets it (gLarryTennisChances). Without a ball he is done. */
void larry_tennis_wait_for_ball(struct Actor *obj)
{
    struct Actor *ball = obj->child;

    if (ball == NULL)
    {
        obj->state = larry_tennis_go_home;
        return;
    }

    if (ball->baseX > ball->posX)
        return;

    /* still more than four frames to go */
    if (PATH_END - ball->progress > ball->motionStart * ball->motionSpeed / 256 * 4)
        return;

    if ((u32)rand_below(100, mt19937_next()) < gLarryTennisChances[obj->work.tennis.count])
    {
        PLAY_ONCE(obj, LARRY_STARTS_STROKE);
        obj->state = larry_tennis_hit_back;
        obj->work.tennis.count++;
    }
    else
    {
        obj->state = larry_tennis_miss;
    }
}

void larry_tennis_hit_back(struct Actor *obj)
{
    struct Actor *ball;

    PLAY_ONCE(obj, LARRY_STRIKES);
    ball = obj->child;
    if (ball == NULL)
    {
        ball = actor_spawn_child(obj, SPRITE_KOOPALING_FIRE, NULL);
        MOVE_BY(ball, 4, 1, 40);
        BALL_SHADOW(ball, obj->work.tennis.count);
    }

    contact_list_add_enemy(ball);
    ball->handlers[CONTACT_HAMMER] = tennis_ball_on_hammer;
    effect_spawn_at(EFFECT_LARRY_STRIKES, BASE_PX(obj), obj);
    ball->state = tennis_ball_start;
    obj->state = larry_tennis_follow_through;
    play_sound(SE_SHOT_BOUNCES, -1);
}

void tennis_ball_start(struct Actor *ball)
{
    struct ActorPart *bro = ball->target->part;
    u32 stroke = ball->part->body.work.tennis.count;

    path_set_end(ball, TO_PIXELS(bro->homeX) - 8, TO_PIXELS(bro->homeY), TO_PIXELS(bro->homeZ) + 16, -1);
    path_set_jump(ball, gTennisBallSpeeds[stroke], 80);
    ball->part->onceScale = gTennisBallDamage[stroke];
    ball->sprite->scaleX = ball->sprite->scaleY = gTennisBallSizes[stroke];
    ball->sprite->oam.flipX = 1;
    ball->work.tennis.count = 0;

    ball->state = tennis_ball_fly;
}

/* It flies back to Larry. */
s32 tennis_ball_on_hammer(struct Actor *ball, struct Actor *bro, s32 face)
{
    u32 result;

    result = hammer_contact_check(ball, bro, face);
    if (result == CONTACT_PARRIED)
    {
        struct ActorPart *larry = ball->part;
        struct Actor *thrower = &larry->body;

        path_set_end(ball, TO_PIXELS(thrower->baseX) + 4, TO_PIXELS(thrower->baseY) + 1,
                     TO_PIXELS(thrower->baseZ) + 40, -1);
        path_set_jump(ball, gTennisBallSpeeds[larry->body.work.tennis.count], 80);
        effect_spawn_at(EFFECT_SHOT_RETURNED, BASE_PX(bro), bro);
        ball->sprite->oam.flipX = 0;
        ball->work.tennis.count = 0;

        ball->state = tennis_ball_fly;
    }

    return result;
}

/* When there are two rings, one flies in front of the bros and one behind them. */
void wendy_rings_throw(struct Actor *obj)
{
    struct ActorPart *mario;
    struct ActorPart *luigi;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, WENDY_THROWS_RINGS);
        mario = gWorld->heroes[PARTY_MARIO];
        luigi = gWorld->heroes[PARTY_LUIGI];

        if (mario->body.mode.side == SIDE_HERO)
        {
            if (luigi->body.mode.side == SIDE_HERO)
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

void wendy_ring_fly(struct Actor *obj)
{
    s32 broDepth;
    s32 depth;

    if (obj->sprite->flags.mode == ANIM_HOLD_LAST && obj->sprite->flags.animDone)
    {
        PLAY(obj, WENDY_RING_FLIES);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = enemy_attack_hit;
    }

    broDepth = obj->target->drawDepth;

    if (obj->work.wendyRing.inFront != 0)
        depth = broDepth - 2;
    else
        depth = broDepth + 2;

    obj->drawDepth = depth;

    if (!wendy_ring_step_curve(obj))
    {
        PLAY(obj, WENDY_RING_LIES);
        contact_list_remove(obj);
        obj->part->enemyState--;
        obj->state = wendy_ring_wait_for_others;
    }
}

/* Wendy's timer is 0 while the rings are not ready, 1 when they are, 2 after her signal. */
void wendy_ring_wait_for_wendy(struct Actor *obj)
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
        PLAY_ONCE(obj, WENDY_RING_WIDENS);
        obj->state = wendy_ring_threaten;
        play_sound(SE_WIND_UP, -1);
    }
}

/* A ring has a half behind the bro and one in front of him. ActorPart.enemyState counts the halves that are
 * still flying. */
void wendy_ring_spawn(struct Actor *obj, struct Actor *bro, s16 dx, s16 dy, s16 dz, u16 shadow,
                      void (*state)(struct Actor *))
{
    struct Actor *front;
    struct Actor *back;
    struct Sprite *backSprite;

    front = actor_spawn_child(obj, SPRITE_WENDY_RING_FRONT, NULL);
    back = actor_spawn_child(obj, SPRITE_WENDY_RING_BACK, NULL);

    back->posX = front->posX = back->baseX = front->baseX = front->baseX + PIXELS(dx);
    back->posY = front->posY = back->baseY = front->baseY = front->baseY + PIXELS(dy);
    back->posZ = front->posZ = back->baseZ = front->baseZ = front->baseZ + PIXELS(dz);
    front->target = bro;
    back->target = bro;
    backSprite = back->sprite;
    front->sprite->flags.mode = ANIM_HOLD_LAST;
    backSprite->flags.mode = ANIM_HOLD_LAST;

    front->state = state;
    back->state = state;
    back->drawDepth = obj->drawDepth + 1;
    front->drawDepth = obj->drawDepth - 1;
    back->work.wendyRing.inFront = 0;
    front->work.wendyRing.inFront = 1;
    obj->part->enemyState += 2;

    if (shadow != 0)
        back->showFlags.shadow = shadow - 1;
    else
        back->flags.noShadow = 1;

    back->flags.noShadow = 1;
}

/* path_set_jump on the ground: y goes up to `peak` on its way, not the height. */
void wendy_ring_set_curve(struct Actor *obj, u32 speed, u32 peak)
{
    s32 toPeak;
    s32 fromPeak;
    s32 x;
    s32 y;
    u32 height;
    s32 spanX;
    s32 spanZ;
    s32 spanY;
    s32 len;

    x = PIXELS((s16)obj->targetY);
    y = PIXELS((s16)(obj->targetY >> 16));
    height = arc_through_peak(&toPeak, &fromPeak, x, y, PIXELS(peak));
    obj->arcHeight = height;
    peak = (s16)height;

    PATH_SPAN(spanX, obj->targetX);
    PATH_SPAN(spanZ, obj->targetZ);
    spanY = DIV(((toPeak * ((s32)peak - (s16)obj->targetY)) / 64) * toPeak, fromPeak * (fromPeak / 64));
    len = SQRT(spanX * spanX + spanY * spanY + spanZ * spanZ);
    obj->motionStart = len != 0 ? DIV((speed << 6) + len / 2, len) : PATH_END;

    obj->flags.absTarget = 0;
    obj->dhStep = toPeak;
    obj->arcBend = fromPeak;
}

/* path_step for such a curve. */
bool wendy_ring_step_curve(struct Actor *obj)
{
    s32 progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 256;

    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress < PATH_END)
    {
        obj->posX = (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (PATH_END - progress)) / 64;
        obj->posZ = (PATH_TO(obj->targetZ) * progress + PATH_FROM(obj->targetZ) * (PATH_END - progress)) / 64;

        if (obj->arcBend == 0)
        {
            obj->posY =
                (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (PATH_END - progress)) / 64;
        }
        else
        {
            obj->posY = parabola_height(progress, obj->dhStep, obj->arcBend, PIXELS(obj->arcHeight));
        }

        return true;
    }

    obj->posX = PIXELS(PATH_TO(obj->targetX));
    obj->posY = PIXELS(PATH_TO(obj->targetY));
    obj->posZ = PIXELS(PATH_TO(obj->targetZ));
    obj->flags.absTarget = 1;

    return false;
}

void wendy_ring_threaten(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, WENDY_RING_STAYS_WIDE);
        obj->timer = 32;
        obj->state = wendy_ring_rise;
    }
}

void wendy_ring_wait_for_others(struct Actor *obj)
{
    if (obj->part->enemyState == 0)
    {
        obj->timer = 16;
        obj->state = wendy_ring_wait_for_wendy;
    }
}

void wendy_ring_start_front(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->target->part->homeX), TO_PIXELS(obj->target->part->homeY),
                 TO_PIXELS(obj->baseZ), FIXED(1));
    wendy_ring_set_curve(obj, 896, 164);
    obj->state = wendy_ring_fly;
}

void wendy_ring_start_behind(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->target->part->homeX), TO_PIXELS(obj->target->part->homeY),
                 TO_PIXELS(obj->baseZ), FIXED(1));
    wendy_ring_set_curve(obj, FIXED(2.5), 60);
    obj->state = wendy_ring_fly;
}

void wendy_rings_give_signal(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        PLAY_ONCE(obj, WENDY_GIVES_SIGNAL);
        obj->state = wendy_rings_signal_end;
    }
}

/* Leaves sparks behind. */
void tennis_ball_fly(struct Actor *obj)
{
    if (obj->work.tennis.count == 0)
    {
        effect_spawn_at(EFFECT_TENNIS_BALL_SMOKE, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) - 1,
                        TO_PIXELS(obj->baseZ) - 1, obj);
        obj->work.tennis.count = 4;
    }

    obj->work.tennis.count--;
    path_step(obj);
    if (obj->flags.arrived)
    {
        actor_release(obj);
        obj->state = NULL;
    }
}

void larry_tennis_go_home(struct Actor *obj)
{
    if (gWorld->blockingTasks == NULL)
    {
        GO_HOME(obj, FIXED(4));
        PLAY(obj, KOOPALING_WALKS);
        obj->state = larry_tennis_end;
        play_sound(SE_ENEMY_WALK, -1);
    }
}

/* The ball hits him. */
void larry_tennis_miss(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        bro_attack_hit(obj->target, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                       HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER);
        obj->hitEffect = EFFECT_LARRY_LOSES_RACKET;
        obj->state = larry_tennis_go_home;
        play_sound(SE_SHOT_BURST, -1);
    }
}

void larry_tennis_follow_through(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, LARRY_LIFTS_RACKET);
        obj->state = larry_tennis_get_ready;
    }
}

/* State of a bro: he turns round and round. */
void koopaling_whirl_bro_is_carried(struct Actor *bro)
{
    if (-bro->part->id != -PART_ID_MARIO)
        PLAY_SPRITE(bro, BRO_TURNS_ROUND, SPRITE_LUIGI_DOWN);
    else
        PLAY_SPRITE(bro, BRO_TURNS_ROUND, SPRITE_MARIO_DOWN);

    bro->state = koopaling_whirl_bro_waits;
}

/* Gives the bros that are still in the battle a state. */
void koopaling_whirl_set_bros_state(void (*state)(struct Actor *obj))
{
    struct ActorPart *bro = gWorld->heroes[PARTY_MARIO];

    if (bro->body.mode.side == SIDE_HERO)
        bro->body.state = state;
    bro = gWorld->heroes[PARTY_LUIGI];
    if (bro != NULL && bro->body.mode.side == SIDE_HERO)
        bro->body.state = state;
}

s32 koopaling_whirl_on_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 hit = enemy_hit_by_hammer(obj, partner, face);

    if (hit != 0)
        return hit;

    obj->state = koopaling_whirl_break_off;
    return CONTACT_PARRIED;
}

/* It does not hurt anybody yet. */
s32 koopaling_whirl_on_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    return 0;
}

void koopaling_whirl_go_home(struct Actor *obj)
{
    GO_HOME(obj, FIXED(3));
    obj->work.whirl.flags = 0;
    obj->state = koopaling_whirl_come_out;
}

/* Wendy throws a ring around each bro. When she gives the signal they close, and the bros have to jump out
 * of them. */
u32 wendy_rings_start(struct Actor *obj)
{
    obj->state = wendy_rings_approach;
    obj->part->enemyState = 0;
    return 1;
}

/* Larry plays tennis with the bro, who has to hit the ball back with the hammer. The ball gets faster and
 * stronger with every stroke, until one of them misses it. */
u32 larry_tennis_start(struct Actor *obj)
{
    /* Step handler: hands the object over to larry_tennis_approach at normal speed (0x100). */
    obj->state = larry_tennis_approach;
    obj->motionSpeed = FIXED(1);
    return 1;
}

/* The Koopaling whirls like a top and circles the bros faster and faster until they are carried along; the
 * hammer stops it. */
u32 koopaling_whirl_start(struct Actor *obj)
{
    obj->state = koopaling_whirl_hide;
    return 1;
}

void wendy_ring_rise(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer == 0)
    {
        PLAY_ONCE(obj, WENDY_RING_CLOSES);
        obj->state = wendy_ring_close;
        play_sound(SE_COMES_DOWN, -1);
    }
}

void wendy_rings_signal_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        obj->timer++;
        PLAY_SPRITE(obj, REST_ACTION, OWN_SPRITE);
        obj->state = wendy_rings_go_home;
    }
}

void wendy_rings_approach(struct Actor *obj)
{
    path_set_end(obj, 138, 108, 0, FIXED(1));
    path_set_speed(obj, FIXED(3.5));
    PLAY(obj, WENDY_WALKS);
    obj->state = wendy_rings_wind_up;
    play_sound(SE_ENEMY_WALK, -1);
}

void larry_tennis_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        ATTACK_OVER(obj);
        sound_stop_song(SE_ENEMY_WALK);
    }
}

void larry_tennis_get_ready(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, LARRY_HOLDS_RACKET);
        obj->state = larry_tennis_wait_for_ball;
    }
}

void larry_tennis_approach(struct Actor *obj)
{
    path_set_end(obj, obj->work.tennis.x, obj->work.tennis.y, 0, FIXED(1));
    path_set_speed(obj, FIXED(3));
    PLAY(obj, KOOPALING_WALKS);
    obj->state = larry_tennis_arrive;
    play_sound(SE_ENEMY_WALK, -1);
}

void koopaling_whirl_bro_waits(struct Actor *obj)
{
}

void koopaling_whirl_break_off(struct Actor *obj)
{
    GO_HOME(obj, FIXED(3));
    PLAY(obj, KOOPALING_WALKS_BACK);
    obj->state = koopaling_whirl_break_off_end;
}

void koopaling_whirl_come_out(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, KOOPALING_STOPS_WHIRLING);
        if (gWorld->blockingTasks == NULL && obj->work.whirl.flags == 0)
        {
            koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_hurt);
            obj->work.whirl.flags = WHIRL_BROS_REACTED;
        }

        effect_spawn_at(EFFECT_WHIRL_STOPS, BASE_PX(obj), obj);
        obj->state = koopaling_whirl_end;
    }
}

void koopaling_whirl_hide(struct Actor *obj)
{
    PLAY(obj, KOOPALING_STARTS_TO_WHIRL);
    obj->state = koopaling_whirl_approach;
    play_sound(SE_ENEMY_FIRE, -1);
}

/* A bro who is down is not hit. */
void wendy_ring_close(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct Actor *bro;

        PLAY_ONCE(obj, WENDY_RING_IS_SHUT);
        bro = obj->target;
        bro->mode.hurt = bro->part->hp == 0;
        obj->state = wendy_ring_hurt;
    }
}

/* Waits until all rings are gone. */
void wendy_rings_go_home(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        GO_HOME(obj, FIXED(4));
        PLAY(obj, WENDY_WALKS);
        obj->state = wendy_rings_end;
        play_sound(SE_ENEMY_WALK, -1);
    }
}

void wendy_rings_wind_up(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, WENDY_LIFTS_RINGS);
        obj->state = wendy_rings_throw;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

void larry_tennis_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, KOOPALING_STANDS_STILL);
        obj->state = larry_tennis_start_fire;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

/* State of a bro when the Koopaling is back in its place. */
void koopaling_whirl_bro_is_hurt(struct Actor *obj)
{
    ATTACK_OVER(obj);
    enemy_attack_hit(&gWorld->slots[0]->body, obj, FACE_UNKNOWN);
}

void koopaling_whirl_break_off_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        ATTACK_OVER(obj);
    }
}

static inline bool whirl_waits_for_bros(struct Actor *obj)
{
    return !(obj->work.whirl.flags & WHIRL_BROS_REACTED);
}

/* Waits for the bros to be free, to hurt them, and for its own animation. */
void koopaling_whirl_end(struct Actor *obj)
{
    if (gWorld->blockingTasks == NULL && whirl_waits_for_bros(obj))
    {
        koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_hurt);
        obj->work.whirl.flags |= WHIRL_BROS_REACTED;
    }

    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE(obj, REST_ACTION, OWN_SPRITE);
        obj->work.whirl.flags |= WHIRL_STANDS_UP;
    }

    if (obj->work.whirl.flags >= (WHIRL_BROS_REACTED | WHIRL_STANDS_UP))
        obj->state = NULL;
}

/* Hits the bro unless he is above it. */
void wendy_ring_hurt(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.hurt && target->baseZ <= obj->baseZ)
        enemy_attack_hit(obj, target, FACE_UNKNOWN);
    if (obj->sprite->flags.animDone)
    {
        effect_spawn_at(EFFECT_WENDY_RING_BURSTS, BASE_PX(obj), obj);
        actor_release(obj);
        play_sound(SE_WIND_UP, -1);
        play_sound(SE_COMES_DOWN, -1);
    }
}

void wendy_rings_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        ATTACK_OVER(obj);
        sound_stop_song(SE_ENEMY_WALK);
    }
}

void larry_tennis_start_fire(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, KOOPALING_GATHERS_FIRE);
        effect_spawn_at(EFFECT_LARRY_GATHERS_FIRE, BASE_PX(obj), obj);
        obj->timer = 0;
        obj->work.tennis.count = 4;
        obj->state = larry_tennis_gather_fire;
        play_sound(SE_SPIN, -1);
    }
}
