/* Attacks of the Pestnut: it rolls at the hero or sneaks up on it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/enemies/pestnut.h"
#include "battle/enemies/unpacking.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* the two attacks of a Pestnut, in pixels and pixels per frame */
enum PestnutRollWork
{
    PESTNUT_ROLL_SPEED,
    PESTNUT_ROLL_AIM_TIME
};

enum PestnutSneakWork
{
    PESTNUT_SNEAK_LEAVE_X, /* where it leaves the screen; overwritten at once */
    PESTNUT_SNEAK_FROM_X,  /* where it comes back, seen from the hero */
    PESTNUT_SNEAK_SPEED
};

enum PestnutAction
{
    PESTNUT_STANDS = 0,
    PESTNUT_ROLLS = 2,
    PESTNUT_AIMS = 3, /* spins on the spot */
    PESTNUT_ROLLS_AT_BRO = 4,
    PESTNUT_ROLLS_HOME = 5
};

static void pestnut_roll_go_home(Actor *obj);
static void pestnut_sneak_leave(Actor *obj);
static void pestnut_sneak_run(Actor *obj);
static void pestnut_roll_start(Actor *obj);
static void pestnut_roll_curl_up(Actor *obj);

static void pestnut_sneak_start(Actor *obj);
static void pestnut_sneak_hop(Actor *obj);
static void pestnut_roll_aim(Actor *obj);
static void pestnut_roll_end(Actor *obj);
static s32 pestnut_sneak_hit_by_jump(Actor *obj, Actor *partner, s32 face);
static void pestnut_sneak_go_home(Actor *obj);
static void pestnut_sneak_end(Actor *obj);

static void pestnut_roll_approach(Actor *obj)
{
    if (--obj->timer < 0)
    {
        obj->targetX = obj->target->part->homeX + 44 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(4.0);
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, PESTNUT_ROLLS, SAME_SPRITE, 0);
        obj->state = pestnut_roll_aim;
    }
}

static void pestnut_roll_run(Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = obj->work[PESTNUT_ROLL_SPEED] * ONE_PIXEL;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PESTNUT_ROLLS_AT_BRO, SAME_SPRITE, 0);
        obj->timer = 8;
        obj->state = pestnut_roll_go_home;
    }
}

static void pestnut_roll_go_home(Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(6.0);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PESTNUT_ROLLS_HOME, SAME_SPRITE, 0);
        obj->state = pestnut_roll_end;
    }
}

static void pestnut_sneak_hopping(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        sprite_set_action(obj, PESTNUT_ROLLS, SAME_SPRITE, 0);
        obj->sprite->flipX ^= 1;

        play_sound(SE_ENEMY_ROLL, -1);
        obj->timer = 32;
        obj->state = pestnut_sneak_leave;
    }
}

static void pestnut_sneak_leave(Actor *obj)
{
    if (--obj->timer < 0)
    {
        obj->targetX = obj->target->part->homeX + obj->work[PESTNUT_SNEAK_LEAVE_X] * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->targetX = 272 * ONE_PIXEL;
        obj->arrived = 1;
        obj->motionSpeed = obj->work[PESTNUT_SNEAK_SPEED] * ONE_PIXEL;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 20;
        obj->state = pestnut_sneak_run;
    }
}

/* Pestnut sneaks up on a hero: when its timer has run out, it appears at the side of the hero and rolls at
 * him, then goes home. */
static void pestnut_sneak_run(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer < 0)
        {
            /* a jump on the rolling Pestnut has its own effect */
            contact_list_add_enemy(obj);
            obj->handlers[CONTACT_JUMP] = pestnut_sneak_hit_by_jump;

            /* Pestnut starts at a set offset from the hero */
            ActorPart *part = obj->target->part;
            obj->baseX = part->homeX + obj->work[PESTNUT_SNEAK_FROM_X] * ONE_PIXEL;
            obj->pos.x = obj->baseX;
            obj->baseY = part->homeY;
            obj->pos.y = obj->baseY;
            obj->baseZ = part->homeZ;
            obj->pos.z = obj->baseZ;

            /* it rolls a few pixels past the hero */
            obj->targetX = part->homeX + 4 * ONE_PIXEL;
            obj->targetY = part->homeY;
            obj->targetZ = part->homeZ;
            obj->arrived = 1;
            obj->motionSpeed = obj->work[PESTNUT_SNEAK_SPEED] * ONE_PIXEL;
            obj->motionStart = 0;
            start_motion(obj);
            sprite_set_action(obj, PESTNUT_ROLLS_AT_BRO, SAME_SPRITE, 0);
            obj->state = pestnut_sneak_go_home;
        }
    }
}

u32 pestnut_random(Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
        obj->state = pestnut_roll_start;
    else
        obj->state = pestnut_sneak_start;

    return 1;
}

/* The arguments: its speed and how long it takes aim. */
bool pestnut_roll(Actor *obj)
{
    obj->state = pestnut_roll_start;
    return true;
}

static void pestnut_roll_start(Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = pestnut_roll_curl_up;
}

static void pestnut_roll_curl_up(Actor *obj)
{
    sprite_set_action(obj, PESTNUT_ROLLS, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_ROLL, -1);
    obj->timer = 48;
    obj->state = pestnut_roll_approach;
}

/* It leaves the screen on the right and comes back at the hero from a given side. The arguments: unused,
 * where it comes back, in pixels from the hero, and its speed. */
bool pestnut_sneak(Actor *obj)
{
    obj->state = pestnut_sneak_start;
    return true;
}

static void pestnut_sneak_start(Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = pestnut_sneak_hop;
}

static void pestnut_sneak_hop(Actor *obj)
{
    s32 ground;

    obj->ground = ground = obj->part->homeZ;
    obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, ground - obj->baseZ, 20 * ONE_PIXEL,
                                Q8(4.8), Q8(0.99), NULL);
    play_sound(SE_HOP, -1);
    obj->state = pestnut_sneak_hopping;
}

static void pestnut_roll_aim(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, PESTNUT_AIMS, SAME_SPRITE, 0);
        obj->timer = obj->work[PESTNUT_ROLL_AIM_TIME];
        obj->state = pestnut_roll_run;
    }
}

static void pestnut_roll_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_ROLL);
        actor_end_attack(obj);
    }
}

static void pestnut_sneak_resume(Actor *obj)
{
    if (obj->sprite->anim == PESTNUT_STANDS)
    {
        sprite_set_action(obj, PESTNUT_ROLLS, SAME_SPRITE, 0);
        obj->state = obj->onHit;
    }
}

static s32 pestnut_sneak_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    u32 result;

    obj->onHit = obj->state;
    result = enemy_hit_by_jump(obj, partner, face);
    if (result == 0)
        obj->state = pestnut_sneak_resume;

    return result;
}

static void pestnut_sneak_go_home(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(4.0);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, PESTNUT_ROLLS, SAME_SPRITE, 0);
        obj->state = pestnut_sneak_end;
    }
}

static void pestnut_sneak_end(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_ROLL);
        obj->sprite->flipX ^= 1;
        actor_end_attack(obj);
    }
}
