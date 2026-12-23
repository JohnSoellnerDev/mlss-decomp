/* The two attacks Rookie and Popple do together: Rookie sets Popple on fire, whirls him round and throws him
 * at a hero, or leaps high with him and rams him head first into the ground so that shock waves run both ways.
 * The actor is Rookie, slot 0 is Popple. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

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
    POPPLE_SOOTY_WALKS = 4, /* black and smoking */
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
    SPRITE_QUAKE_WAVE = 0x40BA, /* one side of it, as high as a bro */
    SPRITE_ROOKIE_SLAM_FALL = 0x40BB /* both of them, Popple upside down */
};

enum RookieAndPoppleEffect
{
    EFFECT_ROOKIE_WALK_DUST = 0x21A6, /* while he whirls Popple round */
    EFFECT_ROOKIE_THROWS_POPPLE = 0x21C6, /* four white sparks */
    EFFECT_POPPLE_HITS_HERO = 0x21E1, /* yellow sparks */
    EFFECT_POPPLE_SMOKES = 0x21E9,
    EFFECT_POPPLE_KNOCKED_UP = 0x21F2, /* Popple flies up from the ground */
    EFFECT_ROOKIE_LEAPS = 0x21FB, /* smoke to both sides */
    EFFECT_SLAM_SHAKES_MAP = 0x2204, /* both the same */
    EFFECT_SLAM_SHAKES_MAP_2 = 0x220C,
    EFFECT_ROOKIE_LANDS_HOME = 0x2214, /* dust */
    EFFECT_ROOKIE_LIGHTS_POPPLE = 0x2222 /* flames */
};

/* What has become of Popple in the air (work.popple.phase) */
enum PopplePhase
{
    POPPLE_IN_AIR = 0,
    POPPLE_HAS_HIT = 1,
    POPPLE_OUT = 2 /* knocked away, or missed */
};

/* The second layer is a child of Rookie and plays the same actions. */
void rookie_throw_pick_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        struct Actor *child =
            actor_spawn(obj->part, SPRITE_ROOKIE_THROW_2, BASE_PX(obj), obj->sprite->oam.flipX, 1);

        obj->child = child;
        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth - 1;
        child->flags.attached = 1;
        child->state = NULL;
        sprite_set_action(obj, ROOKIE_THROW_PICKS_UP, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_PICKS_UP, 0, 0);
        sprite_hide(gWorld->slots[0]->body.sprite);
        obj->state = rookie_throw_run;
    }
}

void rookie_throw_run(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_ENEMY_CHARGE, -1);
        sprite_set_action(obj, ROOKIE_THROW_WHIRLS, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_WHIRLS, 0, 0);
        WALK_TO(obj, obj->target->part->homeX + PIXELS(160), obj->target->part->homeY, obj->baseZ, 0x100);
        obj->timer = 8;
        obj->state = rookie_throw_aim;
    }
}

void rookie_throw_aim(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_ROOKIE_WALK_DUST, 8);
    if (obj->motionLeft == 0)
    {
        obj->timer = obj->work.args.delay;
        obj->state = rookie_throw_wind_up;
    }
}

/* Popple flies on an arc over speed / 358 frames. */
void rookie_throw_release(struct Actor *obj)
{
    struct Actor *shot;
    s32 dx;
    s32 speed;
    s32 half;
    s32 ratio;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROOKIE_THROW_LETS_GO, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_LETS_GO, 0, 0);
        sound_stop_song(SE_ENEMY_CHARGE);
        effect_spawn_at(EFFECT_ROOKIE_THROWS_POPPLE, BASE_PX(obj), obj);
        shot = &gWorld->slots[0]->body;
        sprite_show(shot->sprite);
        sprite_set_action(shot, POPPLE_BURNS_IN_FLIGHT, SPRITE_POPPLE_BURNT, 0);
        shot->posX = obj->posX - PIXELS(32);
        shot->posY = obj->posY;
        shot->posZ = obj->posZ + PIXELS(8);
        shot->state = popple_thrown_fly;
        shot->touchFlags.hitOnce = 0;
        shot->touchFlags.skipHurt = 0;
        SEND_SHOT(shot, obj);
        shot->handlers[CONTACT_BODY] = popple_thrown_touch;
        shot->handlers[CONTACT_HAMMER] = popple_thrown_hit_by_hammer;
        shot->work.popple.phase = POPPLE_IN_AIR;
        shot->dy = 8;
        obj->state = rookie_throw_watch;
        shot->targetX = obj->target->part->homeX + PIXELS(8);
        shot->u.dx = TO_PIXELS(shot->posX);
        shot->dh = TO_PIXELS(shot->posZ);
        dx = PIXELS(shot->u.dx) - shot->targetX;
        speed = dx / 0x166;
        half = speed / 2;
        ratio = PIXELS(64) / (half * half);
        if (ratio == 1)
            ratio = 2;
        shot->work.popple.curve = -ratio;
        shot->work.popple.frames = speed;
        shot->work.popple.dx = -dx;
        shot->timer = 0;
        play_sound(SE_QUAKE, -1);
    }
}

void rookie_throw_watch(struct Actor *obj)
{
    s32 phase = gWorld->slots[0]->body.work.popple.phase;

    if (phase != POPPLE_IN_AIR)
    {
        if (phase == POPPLE_HAS_HIT)
        {
            sprite_set_action(obj, ROOKIE_THROW_LAUGHS, SPRITE_ROOKIE_THROW, 0);
            sprite_set_action(obj->child, ROOKIE_THROW_LAUGHS, 0, 0);
            obj->state = rookie_throw_cheer;
        }
        else
        {
            sprite_set_action(obj, ROOKIE_WALKS, SPRITE_ROOKIE, 0);
            actor_release(obj->child);
            WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->baseZ, 0x200);
            obj->state = enemy_go_home_when_there;
        }
    }
}

void popple_thrown_fly(struct Actor *obj)
{
    s32 fromMid;
    s32 fromMidSq;
    s32 drop;
    s32 peakH;

    obj->dy--;
    obj->posX = (obj->work.popple.dx * obj->timer) / obj->work.popple.frames + PIXELS(obj->u.dx);
    fromMid = obj->timer - obj->work.popple.frames / 2;
    fromMidSq = fromMid * fromMid;
    drop = obj->work.popple.curve * fromMidSq;
    peakH = PIXELS(obj->dh) + PIXELS(64);
    obj->posZ = drop + peakH;
    obj->timer++;
    if (obj->timer >= obj->work.popple.frames)
    {
        sprite_set_action(obj, POPPLE_STANDS, SPRITE_POPPLE, 0);
        obj->work.popple.phase = POPPLE_OUT;
        obj->state = enemy_go_home_when_there;
    }
}

void popple_thrown_bounce(struct Actor *obj)
{
    obj->posZ += obj->work.hop.speed;
    obj->work.hop.speed -= obj->work.hop.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, POPPLE_SOOTY_WALKS, SPRITE_POPPLE_BURNT, 0);
        obj->drawDepth = obj->target->drawDepth;
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->baseZ, 0x200);
        obj->timer = 8;
        obj->state = popple_thrown_walk_home;
    }
}

void popple_thrown_walk_home(struct Actor *obj)
{
    TRAIL_EFFECT(obj, EFFECT_POPPLE_SMOKES, 8);
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, POPPLE_STANDS, SPRITE_POPPLE, 0);
        obj->state = NULL;
    }
}

s32 popple_thrown_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    contact_list_remove(obj);
    obj->posX = obj->target->part->homeX;
    obj->posY = obj->target->part->homeY;
    obj->posZ = obj->target->part->homeZ;
    enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);
    play_sound(SE_BUMP, -1);
    obj->drawDepth = obj->target->drawDepth - 2;
    sprite_set_action(obj, POPPLE_BURNS_BOUNCES, SPRITE_POPPLE_BURNT, 0);
    effect_spawn_at(EFFECT_POPPLE_HITS_HERO, BASE_PX(obj), obj);
    obj->work.hop.speed = 0x300;
    obj->work.hop.gravity = 0x33;
    obj->work.popple.phase = POPPLE_HAS_HIT;
    obj->state = popple_thrown_bounce;
    return 0;
}

void popple_thrown_drop(struct Actor *obj)
{
    obj->posZ = 0;
    sprite_set_action(obj, POPPLE_SOOTY_WALKS_OFF, SPRITE_POPPLE_BURNT, 0);
    obj->drawDepth = obj->target->drawDepth;
    WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->posZ, 0x200);
    obj->timer = 8;
    obj->work.popple.phase = POPPLE_OUT;
    obj->state = popple_thrown_walk_home;
}

void rookie_slam_pick_up(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_hide(gWorld->slots[0]->body.sprite);
        child = actor_spawn(obj->part, SPRITE_ROOKIE_SLAM_2, BASE_PX(obj), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->drawGroup = obj->drawGroup;
        child->drawDepth = obj->drawDepth - 1;
        child->flags.attached = 1;
        child->state = 0;
        sprite_set_action(obj, ROOKIE_SLAM_PICKS_UP, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_PICKS_UP, 0, 0);
        effect_spawn_at(EFFECT_POPPLE_KNOCKED_UP, BASE_PX(obj), obj);
        obj->state = rookie_slam_charge;
        obj->u.count = 0;
    }
}

void rookie_slam_leap(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROOKIE_SLAM_LEAPS, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_LEAPS, 0, 0);
        effect_spawn_at(EFFECT_ROOKIE_LEAPS, BASE_PX(obj), obj);
        WALK_TO(obj, PIXELS(160), PIXELS(104), PIXELS(160), 0x500);
        play_sound(SE_ENEMY_JUMP, -1);
        obj->state = rookie_slam_at_top;
    }
}

void rookie_slam_turn_over(struct Actor *obj)
{
    struct Actor *rider;

    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, ROOKIE_SLAM_FALLS, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_FALLS, 0, 0);
        obj->work.fall.speed = 0x66;
        obj->work.fall.gravity = 0x33;
        rider = actor_spawn(obj->part, SPRITE_ROOKIE_SLAM_FALL, BASE_PX(obj), obj->sprite->oam.flipX, 1);
        obj->child->child = rider;
        rider->drawGroup = obj->drawGroup;
        rider->drawDepth = obj->drawDepth + 10;
        rider->flags.attached = 0;
        rider->state = NULL;
        obj->state = rookie_slam_fall;
    }
}

/* Two waves run to each side: a slow one that hurts and a fast, half as wide one that can only make a hero
 * stumble. */
void rookie_slam_fall(struct Actor *obj)
{
    struct Actor *leftA;
    struct Actor *rightA;
    struct Actor *leftB;
    struct Actor *rightB;

    obj->child->child->posZ = obj->posZ + PIXELS(16);
    obj->posZ -= obj->work.fall.speed;
    obj->work.fall.speed += obj->work.fall.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        play_sound(SE_BLAST, -1);
        actor_release(obj->child->child);
        sprite_set_action(obj, ROOKIE_SLAM_LANDS, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_LANDS, 0, 0);
        effect_spawn_at(EFFECT_SLAM_SHAKES_MAP, POS_PX(obj), obj);
        effect_spawn_at(EFFECT_SLAM_SHAKES_MAP_2, POS_PX(obj), obj);
        obj->timer = 0x14;

        leftA = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, POS_PX(obj), 1, 1);
        obj->child->child = leftA;
        leftA->drawGroup = obj->drawGroup;
        leftA->drawDepth = 0x7F;
        leftA->work.roll.side = 0;
        leftA->work.roll.speed = 0;
        leftA->flags.noShadow = 1;
        leftA->touchFlags.hitOnce = 0;
        leftA->touchFlags.skipHurt = 0;
        SEND_SHOT(leftA, obj);
        leftA->handlers[CONTACT_BODY] = quake_wave_touch;
        leftA->handlers[CONTACT_JUMP] = NULL;
        leftA->timer = 0x3C;
        leftA->state = quake_wave_wait;

        rightA = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, POS_PX(obj), 0, 1);
        leftA->child = rightA;
        rightA->drawGroup = obj->drawGroup;
        rightA->drawDepth = 0x7F;
        rightA->work.roll.side = 1;
        rightA->work.roll.speed = 0;
        rightA->timer = 0x3C;
        rightA->state = quake_wave_wait;

        leftB = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, POS_PX(obj), 1, 1);
        rightA->child = leftB;
        leftB->drawGroup = obj->drawGroup;
        leftB->drawDepth = 0x7F;
        leftB->work.roll.side = 0;
        leftB->work.roll.speed = 0x33;
        leftB->sprite->scaleX = 0x80;
        leftB->flags.noShadow = 1;
        leftB->state = quake_ripple_run;
        leftB->touchFlags.hitOnce = 0;
        leftB->touchFlags.skipHurt = 0;
        SEND_SHOT(leftB, obj);
        leftB->handlers[CONTACT_BODY] = quake_ripple_touch;
        leftB->handlers[CONTACT_JUMP] = NULL;

        rightB = actor_spawn(obj->part, SPRITE_QUAKE_WAVE, POS_PX(obj), 0, 1);
        leftB->child = rightB;
        rightB->drawGroup = obj->drawGroup;
        rightB->drawDepth = 0x7F;
        rightB->work.roll.side = 1;
        rightB->work.roll.speed = 0x33;
        rightB->state = quake_ripple_run;
        rightB->sprite->scaleX = 0x80;
        obj->state = rookie_slam_part;
    }
}

void rookie_slam_part(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        struct Actor *partner = &gWorld->slots[0]->body;

        sprite_show(partner->sprite);
        partner->posX = obj->posX;
        partner->posY = obj->posY;
        partner->posZ = obj->posZ;
        sprite_set_action(partner, POPPLE_STANDS, SPRITE_POPPLE, 0);
        partner->state = rookie_slam_popple_home;
        partner->targetX = partner->part->homeX;
        partner->targetY = partner->part->homeY;
        ARC_FROM_POS(partner);
        START_ARC(partner, PIXELS(48), 0x66);
        partner->timer = 0;

        sprite_set_action(obj, ROOKIE_SLAM_JUMPS_HOME, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_JUMPS_HOME, 0, 0);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        ARC_FROM_POS(obj);
        START_ARC(obj, PIXELS(48), 0x180);
        obj->timer = 0;
        obj->state = rookie_slam_jump_home;
    }
}

void rookie_slam_popple_home(struct Actor *obj)
{
    s32 arc;

    FLY_ARC(obj, PIXELS(48));
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = obj->part->homeZ;
        obj->state = NULL;
    }
}

void rookie_slam_jump_home(struct Actor *obj)
{
    FLY_ARC(obj, PIXELS(48));
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->posZ = obj->part->homeZ;
        effect_spawn_at(EFFECT_ROOKIE_LANDS_HOME, TO_PIXELS(obj->posX), TO_PIXELS(obj->posY),
                        TO_PIXELS(obj->posZ), obj);
        sprite_set_action(obj, ROOKIE_STANDS, SPRITE_ROOKIE, 0);
        actor_release(obj->child);
        obj->state = enemy_go_home_when_there;
    }
}

void quake_ripple_run(struct Actor *obj)
{
    s32 speed = obj->work.roll.speed + 0x14;
    s32 posX;

    obj->work.roll.speed = speed;
    if (obj->work.roll.side == 0)
    {
        posX = obj->posX - speed;
        obj->posX = posX;
        if (posX < 0)
            posX += 0xFF;
        if ((posX >> 8) > -32)
            return;
        contact_list_remove(obj);
    }
    else
    {
        posX = obj->posX + speed;
        obj->posX = posX;
        if (TO_PIXELS(posX) <= 0xFF)
            return;
    }
    actor_release(obj);
}

/* A chance of 51 % that the hero stumbles. */
s32 quake_ripple_touch(struct Actor *obj, struct Actor *target, s32 face)
{
    u8 roll = mt19937_next() % 100;

    if (roll <= 50 && target->part->hp != 0)
    {
        status_try_tripped(target->part, 200);
        sprite_set_action(target, HERO_STAND, 0, 0);
    }
    obj->state = quake_ripple_run;
}

s32 quake_wave_touch(struct Actor *obj, struct Actor *part, s32 face)
{
    u32 result = enemy_attack_hit(obj, part, FACE_UNKNOWN);

    obj->state = quake_wave_run;
    return result;
}

void quake_wave_run(struct Actor *obj)
{
    s32 speed = obj->work.roll.speed + 0x14;
    s32 newX;

    obj->work.roll.speed = speed;
    if (obj->work.roll.side == 0)
    {
        newX = obj->posX - speed;
        obj->posX = newX;
        if (newX < 0)
            newX += 0xFF;
        if ((newX >> 8) > -32)
            return;
    }
    else
    {
        newX = obj->posX + speed;
        obj->posX = newX;
        if (TO_PIXELS(newX) <= 0xFF)
            return;
    }
    contact_list_remove(obj);
    actor_release(obj);
}

void quake_wave_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
        obj->state = quake_wave_run;
}

void rookie_slam_at_top(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = rookie_slam_turn_over;
    }
}

void rookie_slam_charge(struct Actor *obj)
{
    obj->u.count++;
    if (obj->u.count == 0x46)
        play_sound(SE_DIVE, -1);
    if (obj->u.count == 0x14)
        play_sound(SE_ENEMY_CHARGE, -1);
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROOKIE_SLAM_CROUCHES, SPRITE_ROOKIE_SLAM, 0);
        sprite_set_action(obj->child, ROOKIE_SLAM_CROUCHES, 0, 0);
        obj->state = rookie_slam_leap;
        sound_stop_song(SE_ENEMY_CHARGE);
    }
}

s32 popple_thrown_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 slot = enemy_hit_by_hammer(obj, partner, face);

    if (slot != 0)
        return slot;
    obj->targetZ = PIXELS(3);
    obj->state = popple_thrown_drop;
    return CONTACT_PARRIED;
}

void rookie_throw_cheer(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROOKIE_WALKS, SPRITE_ROOKIE, 0);
        actor_release(obj->child);
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->baseZ, 0x200);
        obj->state = enemy_go_home_when_there;
    }
}

void rookie_throw_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, ROOKIE_THROW_WINDS_UP, SPRITE_ROOKIE_THROW, 0);
        sprite_set_action(obj->child, ROOKIE_THROW_WINDS_UP, 0, 0);
        obj->state = rookie_throw_release;
    }
}

s32 rookie_slam(struct Actor *obj)
{
    obj->state = rookie_slam_call_popple;
    return 1;
}

s32 rookie_throw(struct Actor *obj)
{
    obj->state = rookie_throw_call_popple;
    return 1;
}

void rookie_slam_call_popple(struct Actor *obj)
{
    sprite_set_action(&gWorld->slots[0]->body, POPPLE_BECKONS, 0, 0);
    obj->state = rookie_slam_approach;
}

void rookie_throw_call_popple(struct Actor *obj)
{
    sprite_set_action(&gWorld->slots[0]->body, POPPLE_BECKONS, 0, 0);
    obj->state = rookie_throw_approach;
}

/* Once Popple has finished what he does, both go on; the Rookie walks to Popple. */
#define ROOKIE_WALK_TO_POPPLE(obj, next)                                                \
    {                                                                                   \
        struct Actor *popple = &gWorld->slots[0]->body;                                 \
                                                                                        \
        if (popple->sprite->flags.animDone)                                             \
        {                                                                               \
            sprite_set_action(popple, POPPLE_WAITS_FOR_ROOKIE, 0, 0);                   \
            sprite_set_action(obj, ROOKIE_WALKS, 0, 0);                                 \
            WALK_TO(obj, popple->posX + PIXELS(64), popple->posY, (obj)->baseZ, 0x100); \
            (obj)->state = next;                                                        \
        }                                                                               \
    }

void rookie_slam_approach(struct Actor *obj)
{
    ROOKIE_WALK_TO_POPPLE(obj, rookie_slam_meet);
}

void rookie_throw_approach(struct Actor *obj)
{
    ROOKIE_WALK_TO_POPPLE(obj, rookie_throw_meet);
}

void rookie_slam_meet(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ROOKIE_SLAM_REACHES_OUT, 0, 0);
        obj->state = rookie_slam_pick_up;
    }
}

void rookie_throw_meet(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, ROOKIE_LIGHTS_POPPLE, 0, 0);
        effect_spawn_at(EFFECT_ROOKIE_LIGHTS_POPPLE, BASE_PX(obj), obj);
        obj->state = rookie_throw_load;
        obj->u.count = 0;
    }
}

void rookie_throw_load(struct Actor *obj)
{
    obj->u.count++;
    if (obj->u.count == 0x37)
        play_sound(SE_FLARE, -1);
    if (obj->sprite->flags.animDone)
    {
        struct Actor *partner = &gWorld->slots[0]->body;

        sprite_set_action(obj, ROOKIE_FIRE_ENDS, 0, 0);
        sprite_set_action(partner, POPPLE_BURNS, SPRITE_POPPLE_BURNT, 0);
        obj->state = rookie_throw_loaded;
    }
}

void rookie_throw_loaded(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, ROOKIE_THROW_REACHES_OUT, 0, 0);
        obj->state = rookie_throw_pick_up;
    }
}
