/* The two attacks Rookie and Popple do together: Rookie sets Popple on fire, whirls him round and throws him
 * at a hero, or leaps high with him and rams him head first into the ground so that shock waves run both
 * ways. The actor is Rookie, slot 0 is Popple. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/popple.h"
#include "battle/enemies/rookie.h"
#include "battle/enemies/rookie_and_popple.h"
#include "battle/enemies/shot.h"
#include "battle/status.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

enum HopWork
{
    HOP_PHASE,
    HOP_SPEED,
    HOP_GRAVITY
};

enum RollWork
{
    ROLL_SIDE,
    ROLL_SPEED
};

/* Popple as Rookie throws him */
enum PoppleWork
{
    POPPLE_PHASE, /* 1 he has hit, 2 he was knocked away or missed */
    POPPLE_FRAMES,
    POPPLE_DX,
    POPPLE_CURVE /* negative */
};

/* Actions of SPRITE_ROOKIE_THROW */
enum RookieThrowAction
{
    ROOKIE_THROW_PICKS_UP = 2,
    ROOKIE_THROW_WHIRLS = 3, /* whirls Popple round while he walks up */
    ROOKIE_THROW_WINDS_UP = 5,
    ROOKIE_THROW_LETS_GO = 6,
    ROOKIE_THROW_LAUGHS = 7
};

/* Actions of SPRITE_ROOKIE_SLAM */
enum RookieSlamAction
{
    ROOKIE_SLAM_PICKS_UP = 2, /* and beats him on the ground */
    ROOKIE_SLAM_CROUCHES = 3,
    ROOKIE_SLAM_LEAPS = 4,
    ROOKIE_SLAM_FALLS = 5, /* with Popple head down below him */
    ROOKIE_SLAM_LANDS = 6,
    ROOKIE_SLAM_JUMPS_HOME = 7
};

/* Actions of SPRITE_POPPLE_BURNT */
enum PoppleBurntAction
{
    POPPLE_BURNS = 0,
    POPPLE_BURNS_IN_FLIGHT = 2,
    POPPLE_BURNS_BOUNCES = 3,
    POPPLE_SOOTY_WALKS = 4,    /* black and smoking */
    POPPLE_SOOTY_WALKS_OFF = 5 /* the same, after a hammer has knocked him down */
};

enum RookieAndPoppleSprite
{
    SPRITE_POPPLE = 0x40AA,
    SPRITE_POPPLE_BURNT = 0x40AE, /* in flames, later black */
    SPRITE_ROOKIE = 0x40B3,
    SPRITE_ROOKIE_THROW = 0x40B4, /* with the burning Popple in his hand, in two layers */
    SPRITE_ROOKIE_THROW_2 = 0x40B5,
    SPRITE_ROOKIE_SLAM = 0x40B7, /* the same with Popple as he is */
    SPRITE_ROOKIE_SLAM_2 = 0x40B8,
    SPRITE_QUAKE_WAVE = 0x40BA,      /* one side of it, as high as a bro */
    SPRITE_ROOKIE_SLAM_FALL = 0x40BB /* both of them, Popple upside down */
};

enum RookieAndPoppleEffect
{
    EFFECT_ROOKIE_WALK_DUST = 0x21A6,     /* while he whirls Popple round */
    EFFECT_ROOKIE_THROWS_POPPLE = 0x21C6, /* four white sparks */
    EFFECT_POPPLE_HITS_HERO = 0x21E1,     /* yellow sparks */
    EFFECT_POPPLE_SMOKES = 0x21E9,
    EFFECT_POPPLE_KNOCKED_UP = 0x21F2, /* Popple flies up from the ground */
    EFFECT_ROOKIE_LEAPS = 0x21FB,      /* smoke to both sides */
    EFFECT_SLAM_SHAKES_MAP = 0x2204,   /* both the same */
    EFFECT_SLAM_SHAKES_MAP_2 = 0x220C,
    EFFECT_ROOKIE_LANDS_HOME = 0x2214,   /* dust */
    EFFECT_ROOKIE_LIGHTS_POPPLE = 0x2222 /* flames */
};

/* What has become of Popple in the air (work[POPPLE_PHASE]) */
enum PopplePhase
{
    POPPLE_IN_AIR = 0,
    POPPLE_HAS_HIT = 1,
    POPPLE_OUT = 2 /* knocked away, or missed */
};

static void rookie_throw_run(Actor *obj);
static void rookie_throw_aim(Actor *obj);
static void rookie_throw_watch(Actor *obj);
static void popple_thrown_fly(Actor *obj);
static void popple_thrown_walk_home(Actor *obj);
static s32 popple_thrown_touch(Actor *obj, Actor *partner, s32 face);

static void rookie_slam_fall(Actor *obj);
static void rookie_slam_part(Actor *obj);
static void rookie_slam_popple_home(Actor *obj);
static void rookie_slam_jump_home(Actor *obj);
static void rookie_throw_call_popple(Actor *obj);
static void rookie_throw_approach(Actor *obj);
static void rookie_throw_meet(Actor *obj);
static void rookie_throw_load(Actor *obj);
static void rookie_throw_loaded(Actor *obj);

static void rookie_slam_call_popple(Actor *obj);
static void rookie_slam_approach(Actor *obj);
static void rookie_slam_meet(Actor *obj);
static void rookie_throw_wind_up(Actor *obj);
static void rookie_throw_cheer(Actor *obj);

static s32 popple_thrown_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void rookie_slam_charge(Actor *obj);
static void rookie_slam_at_top(Actor *obj);
static void quake_wave_wait(Actor *obj);
static void quake_wave_run(Actor *obj);
static s32 quake_wave_touch(Actor *obj, Actor *part, s32 face);
static s32 quake_ripple_touch(Actor *obj, Actor *target, s32 face);
static void quake_ripple_run(Actor *obj);

/* The second layer is a child of Rookie and plays the same actions. */
static void rookie_throw_pick_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *child = actor_spawn(obj->part, SPRITE_ROOKIE_THROW_2, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);

        obj->child = child;
        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth - 1;
        child->attached = 1;
        child->state = NULL;

        sprite_set_action(obj, ROOKIE_THROW_PICKS_UP, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_PICKS_UP, SAME_SPRITE, 0);
        sprite_hide(gWorld->slots[0]->body.sprite);
        obj->state = rookie_throw_run;
    }
}

/* ==========================================================================
 * Rookie throws Popple at the hero
 * ========================================================================== */

static void rookie_throw_run(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        play_sound(SE_ENEMY_CHARGE, -1);
        sprite_set_action(obj, ROOKIE_THROW_WHIRLS, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_WHIRLS, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 160 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->motionSpeed = Q8(1.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 8;
        obj->state = rookie_throw_aim;
    }
}

static void rookie_throw_aim(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_ROOKIE_WALK_DUST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 8;
    }

    if (obj->motionLeft == 0)
    {
        obj->timer = obj->work[ARG_DELAY];
        obj->state = rookie_throw_wind_up;
    }
}

/* Popple flies on an arc over speed / 358 frames. */
static void rookie_throw_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* Rookie lets go of Popple and the charge sound stops */
        sprite_set_action(obj, ROOKIE_THROW_LETS_GO, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_LETS_GO, SAME_SPRITE, 0);
        sound_stop_song(SE_ENEMY_CHARGE);
        effect_spawn_at(EFFECT_ROOKIE_THROWS_POPPLE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* Popple appears beside Rookie, already burning */
        Actor *shot = &gWorld->slots[0]->body;
        sprite_show(shot->sprite);
        sprite_set_action(shot, POPPLE_BURNS_IN_FLIGHT, SPRITE_POPPLE_BURNT, 0);
        shot->pos.x = obj->pos.x - 32 * ONE_PIXEL;
        shot->pos.y = obj->pos.y;
        shot->pos.z = obj->pos.z + 8 * ONE_PIXEL;

        /* Popple is thrown: it flies on, and touching it hurts */
        shot->state = popple_thrown_fly;
        shot->hitOnce = 0;
        shot->skipHurt = 0;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;

        contact_list_add_enemy(shot);
        shot->handlers[CONTACT_BODY] = popple_thrown_touch;
        shot->handlers[CONTACT_HAMMER] = popple_thrown_hit_by_hammer;
        shot->work[POPPLE_PHASE] = POPPLE_IN_AIR;
        shot->dy = 8;

        /* Rookie now only watches where Popple comes down */
        obj->state = rookie_throw_watch;
        shot->targetX = obj->target->part->homeX + 8 * ONE_PIXEL;
        shot->dx = shot->pos.x / ONE_PIXEL;
        shot->dh = shot->pos.z / ONE_PIXEL;

        /* the arc is set so that Popple lands at the hero's home place */
        s32 dx = shot->dx * ONE_PIXEL - shot->targetX;
        s32 speed = dx / 358;
        s32 half = speed / 2;
        s32 ratio = 64 * ONE_PIXEL / (half * half);
        if (ratio == 1)
            ratio = 2;

        shot->work[POPPLE_CURVE] = -ratio;
        shot->work[POPPLE_FRAMES] = speed;
        shot->work[POPPLE_DX] = -dx;
        shot->timer = 0;
        play_sound(SE_QUAKE, -1);
    }
}

/* Rookie waits until Popple is down. If Popple hit the hero, Rookie cheers; if not, he walks home. */
static void rookie_throw_watch(Actor *obj)
{
    s32 phase = gWorld->slots[0]->body.work[POPPLE_PHASE];

    /* Popple is down: it hit the hero, or it missed */
    if (phase != POPPLE_IN_AIR)
    {
        /* Popple hit: Rookie laughs and cheers */
        if (phase == POPPLE_HAS_HIT)
        {
            sprite_set_action(obj, ROOKIE_THROW_LAUGHS, SPRITE_ROOKIE_THROW, 0);
            sprite_set_action(obj->child, ROOKIE_THROW_LAUGHS, SAME_SPRITE, 0);
            obj->state = rookie_throw_cheer;
        }
        else
        {
            /* Popple missed: Rookie walks back to his place */
            sprite_set_action(obj, ROOKIE_WALKS, SPRITE_ROOKIE, 0);
            actor_release(obj->child);
            obj->targetX = obj->part->homeX;
            obj->targetY = obj->part->homeY;
            obj->targetZ = obj->baseZ;
            obj->motionSpeed = Q8(2.0);
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = enemy_go_home_when_there;
        }
    }
}

static void popple_thrown_fly(Actor *obj)
{
    obj->dy--;
    obj->pos.x = (obj->work[POPPLE_DX] * obj->timer) / obj->work[POPPLE_FRAMES] + obj->dx * ONE_PIXEL;

    s32 fromMid = obj->timer - obj->work[POPPLE_FRAMES] / 2;
    s32 fromMidSq = fromMid * fromMid;
    s32 drop = obj->work[POPPLE_CURVE] * fromMidSq;
    s32 peakH = obj->dh * ONE_PIXEL + 64 * ONE_PIXEL;
    obj->pos.z = drop + peakH;
    obj->timer++;

    if (obj->timer >= obj->work[POPPLE_FRAMES])
    {
        sprite_set_action(obj, POPPLE_STANDS, SPRITE_POPPLE, 0);
        obj->work[POPPLE_PHASE] = POPPLE_OUT;
        obj->state = enemy_go_home_when_there;
    }
}

static void popple_thrown_bounce(Actor *obj)
{
    obj->pos.z += obj->work[HOP_SPEED];
    obj->work[HOP_SPEED] -= obj->work[HOP_GRAVITY];

    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        sprite_set_action(obj, POPPLE_SOOTY_WALKS, SPRITE_POPPLE_BURNT, 0);
        obj->drawDepth = obj->target->drawDepth;
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->motionSpeed = Q8(2.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 8;
        obj->state = popple_thrown_walk_home;
    }
}

static void popple_thrown_walk_home(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_POPPLE_SMOKES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 8;
    }

    if (obj->motionLeft != 0)
        return;

    sprite_set_action(obj, POPPLE_STANDS, SPRITE_POPPLE, 0);
    obj->state = NULL;
}

static s32 popple_thrown_touch(Actor *obj, Actor *partner, s32 face)
{
    contact_list_remove(obj);
    obj->pos.x = obj->target->part->homeX;
    obj->pos.y = obj->target->part->homeY;
    obj->pos.z = obj->target->part->homeZ;
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);

    play_sound(SE_BUMP, -1);
    obj->drawDepth = obj->target->drawDepth - 2;
    sprite_set_action(obj, POPPLE_BURNS_BOUNCES, SPRITE_POPPLE_BURNT, 0);
    effect_spawn_at(EFFECT_POPPLE_HITS_HERO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);

    obj->work[HOP_SPEED] = Q8(3.0);
    obj->work[HOP_GRAVITY] = Q8(0.2);
    obj->work[POPPLE_PHASE] = POPPLE_HAS_HIT;
    obj->state = popple_thrown_bounce;
    return 0;
}

static void popple_thrown_drop(Actor *obj)
{
    obj->pos.z = 0;
    sprite_set_action(obj, POPPLE_SOOTY_WALKS_OFF, SPRITE_POPPLE_BURNT, 0);
    obj->drawDepth = obj->target->drawDepth;
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->pos.z;
    obj->motionSpeed = Q8(2.0);

    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);
    obj->timer = 8;
    obj->work[POPPLE_PHASE] = POPPLE_OUT;
    obj->state = popple_thrown_walk_home;
}

/* ==========================================================================
 * Rookie's slam: lift, leap and landing
 * ========================================================================== */

static void rookie_slam_pick_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_hide(gWorld->slots[0]->body.sprite);
        Actor *child = actor_spawn(obj->part, SPRITE_ROOKIE_SLAM_2, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = child;

        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth - 1;
        child->attached = 1;
        child->state = 0;

        sprite_set_action(obj, ROOKIE_SLAM_PICKS_UP, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_PICKS_UP, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_POPPLE_KNOCKED_UP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = rookie_slam_charge;
        obj->frameCount = 0;
    }
}

static void rookie_slam_leap(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_SLAM_LEAPS, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_LEAPS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_ROOKIE_LEAPS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        obj->targetX = 160 * ONE_PIXEL;
        obj->targetY = 104 * ONE_PIXEL;
        obj->targetZ = 160 * ONE_PIXEL;
        obj->motionSpeed = Q8(5.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);

        play_sound(SE_JUMP, -1);
        obj->state = rookie_slam_at_top;
    }
}

static void rookie_slam_turn_over(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, ROOKIE_SLAM_FALLS, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_FALLS, SAME_SPRITE, 0);
        obj->work[FALL_SPEED] = Q8(0.4);
        obj->work[FALL_GRAVITY] = Q8(0.2);

        Actor *rider = actor_spawn(obj->part, SPRITE_ROOKIE_SLAM_FALL, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child->child = rider;

        rider->drawGroup = obj->drawGroup;
        rider->drawDepth = obj->drawDepth + 10;
        rider->attached = 0;
        rider->state = NULL;
        obj->state = rookie_slam_fall;
    }
}

/* Two waves run to each side: a slow one that hurts and a fast, half as wide one that can only make a hero
 * stumble. */
static void rookie_slam_fall(Actor *obj)
{
    obj->child->child->pos.z = obj->pos.z + 16 * ONE_PIXEL;
    obj->pos.z -= obj->work[FALL_SPEED];
    obj->work[FALL_SPEED] += obj->work[FALL_GRAVITY];

    /* Rookie lands: the ground shakes */
    if (obj->pos.z <= 0)
    {
        obj->pos.z = 0;
        play_sound(SE_BLAST, -1);
        actor_release(obj->child->child);
        sprite_set_action(obj, ROOKIE_SLAM_LANDS, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_LANDS, SAME_SPRITE, 0);

        /* the map shakes where Rookie landed */
        effect_spawn_at(EFFECT_SLAM_SHAKES_MAP, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
        effect_spawn_at(EFFECT_SLAM_SHAKES_MAP_2, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
        obj->timer = 20;

        /* a slow wave runs out to one side; touching it hurts */
        Actor *leftA = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, obj->pos.x / ONE_PIXEL,
                                   obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL, 1, 1);
        obj->child->child = leftA;

        leftA->drawGroup = obj->drawGroup;
        leftA->drawDepth = 127;
        leftA->work[ROLL_SIDE] = 0;
        leftA->work[ROLL_SPEED] = 0;
        leftA->noShadow = 1;
        leftA->hitOnce = 0;
        leftA->skipHurt = 0;

        leftA->onEnd = actor_end_attack;
        leftA->attack = obj->attack;
        leftA->target = obj->target;
        contact_list_add_enemy(leftA);
        leftA->handlers[CONTACT_BODY] = quake_wave_touch;
        leftA->handlers[CONTACT_JUMP] = NULL;
        leftA->timer = 60;
        leftA->state = quake_wave_wait;

        /* a slow wave runs out to the other side */
        Actor *rightA = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, obj->pos.x / ONE_PIXEL,
                                    obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL, 0, 1);
        leftA->child = rightA;

        rightA->drawGroup = obj->drawGroup;
        rightA->drawDepth = 127;
        rightA->work[ROLL_SIDE] = 1;
        rightA->work[ROLL_SPEED] = 0;
        rightA->timer = 60;
        rightA->state = quake_wave_wait;

        /* a fast, half-width ripple runs out to one side */
        Actor *leftB = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, obj->pos.x / ONE_PIXEL,
                                   obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL, 1, 1);
        rightA->child = leftB;

        leftB->drawGroup = obj->drawGroup;
        leftB->drawDepth = 127;
        leftB->work[ROLL_SIDE] = 0;
        leftB->work[ROLL_SPEED] = Q8(0.2);
        leftB->sprite->scaleX = Q8(0.5);
        leftB->noShadow = 1;
        leftB->state = quake_ripple_run;
        leftB->hitOnce = 0;
        leftB->skipHurt = 0;

        leftB->onEnd = actor_end_attack;
        leftB->attack = obj->attack;
        leftB->target = obj->target;
        contact_list_add_enemy(leftB);
        leftB->handlers[CONTACT_BODY] = quake_ripple_touch;
        leftB->handlers[CONTACT_JUMP] = NULL;

        /* the ripple runs out to the other side */
        Actor *rightB = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, obj->pos.x / ONE_PIXEL,
                                    obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL, 0, 1);
        leftB->child = rightB;

        rightB->drawGroup = obj->drawGroup;
        rightB->drawDepth = 127;
        rightB->work[ROLL_SIDE] = 1;
        rightB->work[ROLL_SPEED] = Q8(0.2);
        rightB->state = quake_ripple_run;
        rightB->sprite->scaleX = Q8(0.5);
        obj->state = rookie_slam_part;
    }
}

/* The arc home for one of the two. */
static void slam_arc_start(Actor *obj, s32 speed)
{
    s32 distX = obj->targetX - obj->dx * ONE_PIXEL;
    s32 distY = obj->targetY - obj->dy * ONE_PIXEL;
    s32 frames = gSqrt(distX * distX + distY * distY) / speed;
    s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));

    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = frames;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
}

/* Once the slam is over, Popple and Rookie both jump back to their home places. */
static void rookie_slam_part(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        /* Popple appears where Rookie landed and stands up */
        Actor *partner = &gWorld->slots[0]->body;

        sprite_show(partner->sprite);
        partner->pos.x = obj->pos.x;
        partner->pos.y = obj->pos.y;
        partner->pos.z = obj->pos.z;
        sprite_set_action(partner, POPPLE_STANDS, SPRITE_POPPLE, 0);
        partner->state = rookie_slam_popple_home;

        /* Popple's home place is the goal of his jump */
        partner->targetX = partner->part->homeX;
        partner->targetY = partner->part->homeY;
        partner->dx = partner->pos.x / ONE_PIXEL;
        partner->dy = partner->pos.y / ONE_PIXEL;
        partner->dh = partner->pos.z / ONE_PIXEL;
        slam_arc_start(partner, Q8(0.4));
        partner->timer = 0;

        /* Rookie jumps home too */
        sprite_set_action(obj, ROOKIE_SLAM_JUMPS_HOME, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_JUMPS_HOME, SAME_SPRITE, 0);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->dx = obj->pos.x / ONE_PIXEL;
        obj->dy = obj->pos.y / ONE_PIXEL;
        obj->dh = obj->pos.z / ONE_PIXEL;
        slam_arc_start(obj, Q8(1.5));
        obj->timer = 0;
        obj->state = rookie_slam_jump_home;
    }
}

static void rookie_slam_popple_home(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 0)
    {
        obj->pos.z = obj->part->homeZ;
        obj->state = NULL;
    }
}

static void rookie_slam_jump_home(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 48 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 0)
    {
        obj->pos.z = obj->part->homeZ;
        effect_spawn_at(EFFECT_ROOKIE_LANDS_HOME, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
        sprite_set_action(obj, ROOKIE_STANDS, SPRITE_ROOKIE, 0);
        actor_release(obj->child);
        obj->state = enemy_go_home_when_there;
    }
}

/* ==========================================================================
 * Rookie's attacks: approach, meet and wind-up
 * ========================================================================== */

bool rookie_throw(Actor *obj)
{
    obj->state = rookie_throw_call_popple;
    return true;
}

static void rookie_throw_call_popple(Actor *obj)
{
    sprite_set_action(&gWorld->slots[0]->body, POPPLE_BECKONS, SAME_SPRITE, 0);
    obj->state = rookie_throw_approach;
}

/* Once Popple has finished what he does, both go on; the Rookie walks to Popple. */
static void rookie_throw_approach(Actor *obj)
{
    Actor *popple = &gWorld->slots[0]->body;

    if (popple->sprite->animDone)
    {
        sprite_set_action(popple, POPPLE_WAITS_FOR_ROOKIE, SAME_SPRITE, 0);
        sprite_set_action(obj, ROOKIE_WALKS, SAME_SPRITE, 0);
        obj->targetX = popple->pos.x + 64 * ONE_PIXEL;
        obj->targetY = popple->pos.y;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = Q8(1.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = rookie_throw_meet;
    }
}

static void rookie_throw_meet(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ROOKIE_LIGHTS_POPPLE, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_ROOKIE_LIGHTS_POPPLE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = rookie_throw_load;
        obj->frameCount = 0;
    }
}

static void rookie_throw_load(Actor *obj)
{
    obj->frameCount++;
    if (obj->frameCount == 55)
        play_sound(SE_FLARE, -1);

    if (obj->sprite->animDone)
    {
        Actor *partner = &gWorld->slots[0]->body;

        sprite_set_action(obj, ROOKIE_FIRE_ENDS, SAME_SPRITE, 0);
        sprite_set_action(partner, POPPLE_BURNS, SPRITE_POPPLE_BURNT, 0);
        obj->state = rookie_throw_loaded;
    }
}

static void rookie_throw_loaded(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_THROW_REACHES_OUT, SAME_SPRITE, 0);
        obj->state = rookie_throw_pick_up;
    }
}

bool rookie_slam(Actor *obj)
{
    obj->state = rookie_slam_call_popple;
    return true;
}

static void rookie_slam_call_popple(Actor *obj)
{
    sprite_set_action(&gWorld->slots[0]->body, POPPLE_BECKONS, SAME_SPRITE, 0);
    obj->state = rookie_slam_approach;
}

/* Once Popple has finished what he does, both go on; the Rookie walks to Popple. */
static void rookie_slam_approach(Actor *obj)
{
    Actor *popple = &gWorld->slots[0]->body;

    if (popple->sprite->animDone)
    {
        sprite_set_action(popple, POPPLE_WAITS_FOR_ROOKIE, SAME_SPRITE, 0);
        sprite_set_action(obj, ROOKIE_WALKS, SAME_SPRITE, 0);
        obj->targetX = popple->pos.x + 64 * ONE_PIXEL;
        obj->targetY = popple->pos.y;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = Q8(1.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = rookie_slam_meet;
    }
}

static void rookie_slam_meet(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ROOKIE_SLAM_REACHES_OUT, SAME_SPRITE, 0);
        obj->state = rookie_slam_pick_up;
    }
}

static void rookie_throw_wind_up(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, ROOKIE_THROW_WINDS_UP, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_WINDS_UP, SAME_SPRITE, 0);
        obj->state = rookie_throw_release;
    }
}

static void rookie_throw_cheer(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_WALKS, SPRITE_ROOKIE, 0);
        actor_release(obj->child);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = Q8(2.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 popple_thrown_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 slot = enemy_hit_by_hammer(obj, partner, face);

    if (slot != 0)
        return slot;

    obj->targetZ = 3 * ONE_PIXEL;
    obj->state = popple_thrown_drop;
    return CONTACT_PARRIED;
}

static void rookie_slam_charge(Actor *obj)
{
    obj->frameCount++;
    if (obj->frameCount == 70)
        play_sound(SE_DIVE, -1);
    if (obj->frameCount == 20)
        play_sound(SE_ENEMY_CHARGE, -1);

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ROOKIE_SLAM_CROUCHES, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_CROUCHES, SAME_SPRITE, 0);
        obj->state = rookie_slam_leap;
        sound_stop_song(SE_ENEMY_CHARGE);
    }
}

static void rookie_slam_at_top(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = rookie_slam_turn_over;
    }
}

/* ==========================================================================
 * Quake waves that run out from a slam
 * ========================================================================== */

static void quake_wave_wait(Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = quake_wave_run;
}

static void quake_wave_run(Actor *obj)
{
    s32 speed = obj->work[ROLL_SPEED] + 20;

    obj->work[ROLL_SPEED] = speed;

    if (obj->work[ROLL_SIDE] == 0)
    {
        obj->pos.x -= speed;
        if (obj->pos.x / ONE_PIXEL > -32)
            return;
    }
    else
    {
        obj->pos.x += speed;
        if (obj->pos.x / ONE_PIXEL < 256)
            return;
    }

    contact_list_remove(obj);
    actor_release(obj);
}

static s32 quake_wave_touch(Actor *obj, Actor *part, s32 face)
{
    u32 result = enemy_attack_hit(obj, part, FACE_UNKNOWN);

    obj->state = quake_wave_run;
    return result;
}

/* A chance of 51 % that the hero stumbles. */
static s32 quake_ripple_touch(Actor *obj, Actor *target, s32 face)
{
    u8 roll = mt19937_next() % 100;

    if (roll <= 50 && target->part->hp != 0)
    {
        status_try_tripped(target->part, 200);
        sprite_set_action(target, HERO_STAND, SAME_SPRITE, 0);
    }

    obj->state = quake_ripple_run;
}

static void quake_ripple_run(Actor *obj)
{
    s32 speed = obj->work[ROLL_SPEED] + 20;

    obj->work[ROLL_SPEED] = speed;

    if (obj->work[ROLL_SIDE] == 0)
    {
        obj->pos.x -= speed;
        if (obj->pos.x / ONE_PIXEL > -32)
            return;

        contact_list_remove(obj);
    }
    else
    {
        obj->pos.x += speed;
        if (obj->pos.x / ONE_PIXEL < 256)
            return;
    }

    actor_release(obj);
}
