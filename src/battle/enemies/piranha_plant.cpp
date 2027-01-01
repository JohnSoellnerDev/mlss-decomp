/* Attacks of the Piranha Plants: they spit at the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/piranha_plant.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum PiranhaPlantAction
{
    PIRANHA_PLANT_STANDS = 0,
    PIRANHA_PLANT_AIMS_AT_MARIO = 2, /* upright; at Luigi it leans forward */
    PIRANHA_PLANT_GAPES_AT_MARIO = 3,
    PIRANHA_PLANT_LUNGES_AT_MARIO = 4, /* shuts its mouth, then throws its head forward */
    PIRANHA_PLANT_SPITS_AT_MARIO = 5,

    PIRANHA_PLANT_AIMS_AT_LUIGI = 6,
    PIRANHA_PLANT_GAPES_AT_LUIGI = 7,
    PIRANHA_PLANT_LUNGES_AT_LUIGI = 8,
    PIRANHA_PLANT_SPITS_AT_LUIGI = 9,

    PIRANHA_PLANT_FETCHES_SEED = 10, /* ducks and stretches up again */
    PIRANHA_PLANT_SPITS_SEED = 11,
    PIRANHA_PLANT_SPROUT = 12 /* a little heap of earth */
};

enum PiranhaPlantSprite
{
    SPRITE_PIRANHA_PLANT = 0x4011,
    SPRITE_PIRANHA_FIRE_BALL = 0x40CB,
    SPRITE_PIRANHA_SEED = 0x40CC,
    SPRITE_PIRANHA_SPARK_BALL = 0x40CE /* blue */
};

enum PiranhaPlantEffect
{
    EFFECT_PIRANHA_PLANT_SPITS = 0xC7F,      /* yellow sparks */
    EFFECT_PIRANHA_PLANT_SPITS_SEED = 0xC8E, /* hot rocks */
    EFFECT_PIRANHA_SEED_LANDS = 0xC95        /* a ring of dust */
};

/* What it spits (work[AIM_VARIANT]) */
enum PiranhaBall
{
    PIRANHA_FIRE = 0,
    PIRANHA_SPARK = 1
};

/* Where it spits it, instead of at PARTY_MARIO or PARTY_LUIGI (work[AIM_HERO]): across the left of the
 * field */
enum PiranhaAim
{
    PIRANHA_AT_UPPER_ROW = 2,
    PIRANHA_AT_MIDDLE_ROW = 3,
    PIRANHA_AT_LOWER_ROW = 4
};

static void piranha_seed_fly(Actor *obj);
static void piranha_plant_spit_start(Actor *obj);
static void piranha_plant_sow_start(Actor *obj);
static void piranha_plant_clear_sprout_now(Actor *obj);
static void piranha_plant_spit_aim(Actor *obj);
static void piranha_plant_spit_end(Actor *obj);
static void piranha_ball_fly(Actor *obj);
static void piranha_plant_sow_wait(Actor *obj);

/* The action shows who it aims at. For a row it is the one for Mario or Luigi in turn. */
static void piranha_plant_spit_inhale(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        play_sound(0, -1);

        if (obj->work[AIM_VARIANT] == PIRANHA_FIRE)
            play_sound(SE_WIND_UP, -1);
        else
            play_sound(SE_WIND_UP, -1);

        switch (obj->work[AIM_HERO] & 1)
        {
        case PARTY_MARIO:
            sprite_set_action(obj, PIRANHA_PLANT_GAPES_AT_MARIO, SAME_SPRITE, 0);
            obj->timer = 4;
            break;

        case PARTY_LUIGI:
            sprite_set_action(obj, PIRANHA_PLANT_GAPES_AT_LUIGI, SAME_SPRITE, 0);
            obj->timer = 4;
            break;
        }

        obj->state = piranha_plant_spit_aim;
    }
}

/* ==========================================================================
 * Fireballs and sparks spat at the heroes
 * ========================================================================== */

/* A Piranha Plant spits a fireball or a spark ball at a hero once its spit animation is done; the ball
 * flies on a line over the target. */
static void piranha_plant_spit_shoot(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        Actor *shot;

        play_sound(0, -1);
        effect_spawn_at(EFFECT_PIRANHA_PLANT_SPITS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);

        /* its action shows the hero it spits at */
        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, PIRANHA_PLANT_SPITS_AT_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, PIRANHA_PLANT_SPITS_AT_LUIGI, SAME_SPRITE, 0);

        /* the fire ball or the spark ball, by the plant's kind */
        if (obj->work[AIM_VARIANT] == PIRANHA_FIRE)
        {
            shot =
                actor_spawn(obj->part, SPRITE_PIRANHA_FIRE_BALL, obj->baseX / ONE_PIXEL - 17,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 19, obj->sprite->flipX, 1);
        }
        else
        {
            shot = actor_spawn(obj->part, SPRITE_PIRANHA_SPARK_BALL, obj->baseX / ONE_PIXEL - 17,
                               obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL + 19, obj->sprite->flipX, 1);
        }

        /* the shot is the child of the plant */
        obj->child = shot;
        shot->shadow = 1;
        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;

        /* a jump or a hammer does not stop the shot */
        contact_list_add_enemy(shot);
        shot->handlers[CONTACT_JUMP] = NULL;
        shot->handlers[CONTACT_HAMMER] = NULL;
        shot->handlers[3] = NULL;
        shot->drawGroup = 3;

        /* start point in pixels; targetX/Y become the flight vector (8.8 fixed point) */
        shot->dx = shot->baseX / ONE_PIXEL;
        shot->dy = shot->baseY / ONE_PIXEL;

        /* the flight aims at a hero, or at one of three rows */
        switch (obj->work[AIM_HERO])
        {
        case PARTY_MARIO:
        case PARTY_LUIGI:
            shot->targetX = obj->target->part->homeX - shot->dx * ONE_PIXEL;
            shot->targetY = obj->target->part->homeY - shot->dy * ONE_PIXEL;
            break;

        case PIRANHA_AT_UPPER_ROW:
            shot->targetX = 48 * ONE_PIXEL - shot->dx * ONE_PIXEL;
            shot->targetY = 48 * ONE_PIXEL - shot->dy * ONE_PIXEL;
            break;

        case PIRANHA_AT_MIDDLE_ROW:
            shot->targetX = 48 * ONE_PIXEL - shot->dx * ONE_PIXEL;
            shot->targetY = 104 * ONE_PIXEL - shot->dy * ONE_PIXEL;
            break;

        default: /* PIRANHA_AT_LOWER_ROW */
            shot->targetX = 48 * ONE_PIXEL - shot->dx * ONE_PIXEL;
            shot->targetY = 152 * ONE_PIXEL - shot->dy * ONE_PIXEL;
            break;
        }

        /* the ball flies, and the plant waits */
        shot->state = piranha_ball_fly;
        obj->state = piranha_plant_spit_end;

        /* the sound of the fire or the spark */
        if (obj->work[AIM_VARIANT] == PIRANHA_FIRE)
            play_sound(SE_FIRE_BALL, -1);
        else
            play_sound(SE_ENEMY_SHOOT, -1);
    }
}

/* Spits a seed at (place.x, place.y); a farther throw is higher. */
static void piranha_plant_sow_spit(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 curve;
        s32 duration;

        /* the plant spits a seed */
        sprite_set_action(obj, PIRANHA_PLANT_SPITS_SEED, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_PIRANHA_PLANT_SPITS_SEED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL, obj);

        /* the seed is a new actor, linked to the plant */
        Actor *seed =
            actor_spawn(obj->part, SPRITE_PIRANHA_SEED, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL + 24, obj->sprite->flipX, 1);
        obj->child = seed;

        seed->shadow = 1;
        seed->hitOnce = obj->hitOnce;
        seed->skipHurt = obj->skipHurt;
        seed->onEnd = actor_end_attack;
        seed->attack = obj->attack;
        seed->target = obj->target;

        /* a seed does not stop at a jump or a hammer */
        contact_list_add_enemy(seed);
        seed->handlers[CONTACT_JUMP] = NULL;
        seed->handlers[CONTACT_HAMMER] = NULL;
        seed->handlers[3] = NULL;
        seed->drawGroup = 3;

        /* start in pixels, target 8.8 */
        seed->targetX = obj->work[PLACE_X] * ONE_PIXEL;
        seed->targetY = obj->work[PLACE_Y] * ONE_PIXEL;
        seed->dx = seed->baseX / ONE_PIXEL;
        seed->dy = seed->baseY / ONE_PIXEL;
        seed->dh = seed->baseZ / ONE_PIXEL;

        /* the way sets the duration and the height of the arc */
        s32 dx = seed->targetX - seed->baseX;
        s32 dy = seed->targetY - seed->baseY;
        s32 dist = gSqrt(dx * dx + dy * dy);

        /* height = targetZ - curve * (frames from the top)^2 */
        if (dist < 48 * ONE_PIXEL)
        {
            duration = dist / 128;
            s32 half = duration / 2 - 5;
            curve = 30 * ONE_PIXEL / (half * half);
            seed->targetZ = 30;
        }
        else
        {
            duration = dist / 256;
            s32 half = duration / 2 - 5;
            curve = 80 * ONE_PIXEL / (half * half);
            seed->targetZ = 80;
        }

        if (curve == 1)
            curve = 2;

        seed->work[ARC_CURVE] = -curve;
        seed->work[ARC_FRAMES] = duration;
        seed->work[ARC_DX] = dx;
        seed->work[ARC_DY] = dy;
        seed->timer = 0;
        seed->state = piranha_seed_fly;

        obj->state = piranha_plant_sow_wait;
        play_sound(SE_ENEMY_SPIT, -1);
    }
}

/* ==========================================================================
 * Seeds: growing into new plants
 * ========================================================================== */

/* The seed has landed: a sprout grows there. */
static void piranha_plant_sow_grow(Actor *obj)
{
    if (obj->child == NULL)
    {
        play_sound(SE_TAKE_HOLD, -1);
        effect_spawn_at(EFFECT_PIRANHA_SEED_LANDS, obj->work[PLACE_X], obj->work[PLACE_Y] + 2,
                        obj->baseZ / ONE_PIXEL, obj);

        Actor *sprout = actor_spawn(obj->part, SPRITE_PIRANHA_PLANT, obj->work[PLACE_X], obj->work[PLACE_Y],
                                    obj->baseZ, obj->sprite->flipX, 1);
        sprite_set_action(sprout, PIRANHA_PLANT_SPROUT, SAME_SPRITE, 0);
        obj->child = sprout;

        sprout->shadow = 1;
        sprout->hitOnce = obj->hitOnce;
        sprout->skipHurt = obj->skipHurt;
        sprout->onEnd = actor_end_attack;
        sprout->target = obj->target;
        sprout->attack = NULL;

        obj->timer = 1;
        obj->state = enemy_go_home_when_there;
    }
}

static void piranha_seed_fly(Actor *obj)
{
    obj->sprite->rotation += 0x800;
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    s32 fromPeak = obj->timer + 6;
    fromPeak -= obj->work[ARC_FRAMES] / 2;
    s32 drop = fromPeak * fromPeak;
    drop = obj->work[ARC_CURVE] * drop;
    obj->pos.z = drop + obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->pos.z < 4 * ONE_PIXEL)
    {
        obj->timer = -1;
        actor_release(obj);
    }
}

/* The red Piranha Plant spits a fireball at the hero, the blue one (piranha_plant_spark) a ball of
 * lightning. */
bool piranha_plant_fire(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->work[AIM_VARIANT] = PIRANHA_FIRE;
    obj->state = piranha_plant_spit_start;
    return true;
}

/* Spits a seed that grows into another Piranha Plant. */
bool piranha_plant_sow(Actor *obj)
{
    obj->state = piranha_plant_sow_start;
    return true;
}

/* Spits past the heroes: attack parameter 0 to 2 is the row. */
bool piranha_plant_fire_at_row(Actor *obj)
{
    if (obj->work[AIM_HERO] < 0 || obj->work[AIM_HERO] > 2)
        obj->work[AIM_HERO] = PIRANHA_AT_UPPER_ROW;
    else
        obj->work[AIM_HERO] += PIRANHA_AT_UPPER_ROW;

    obj->work[AIM_VARIANT] = PIRANHA_FIRE;
    obj->state = piranha_plant_spit_start;
    return true;
}

/* Lets the sprout wither. */
bool piranha_plant_clear_sprout(Actor *obj)
{
    obj->state = piranha_plant_clear_sprout_now;
    return true;
}

bool piranha_plant_spark(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->work[AIM_VARIANT] = PIRANHA_SPARK;
    obj->state = piranha_plant_spit_start;
    return true;
}

bool piranha_plant_spark_at_row(Actor *obj)
{
    if (obj->work[AIM_HERO] < 0 || obj->work[AIM_HERO] > 2)
        obj->work[AIM_HERO] = PIRANHA_AT_UPPER_ROW;
    else
        obj->work[AIM_HERO] += PIRANHA_AT_UPPER_ROW;

    obj->work[AIM_VARIANT] = PIRANHA_SPARK;
    obj->state = piranha_plant_spit_start;
    return true;
}

static void piranha_plant_spit_start(Actor *obj)
{
    if (obj->child != NULL)
        actor_release(obj->child);

    if (is_unpacking() == 0)
    {
        switch (obj->work[AIM_HERO] & 1)
        {
        case PARTY_MARIO:
            sprite_set_action(obj, PIRANHA_PLANT_AIMS_AT_MARIO, SAME_SPRITE, 0);
            break;
        case PARTY_LUIGI:
            sprite_set_action(obj, PIRANHA_PLANT_AIMS_AT_LUIGI, SAME_SPRITE, 0);
            break;
        }

        obj->state = piranha_plant_spit_inhale;
    }
}

static void piranha_plant_sow_start(Actor *obj)
{
    if (obj->child != NULL)
    {
        obj->state = enemy_go_home_when_there;
    }
    else if (is_unpacking() == 0)
    {
        sprite_set_action(obj, PIRANHA_PLANT_FETCHES_SEED, SAME_SPRITE, 0);
        obj->state = piranha_plant_sow_spit;
    }
}

static void piranha_plant_clear_sprout_now(Actor *obj)
{
    if (obj->child != NULL)
        actor_release(obj->child);

    obj->state = enemy_go_home_when_there;
}

static void piranha_plant_spit_aim(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if ((obj->work[AIM_HERO] & 1) == PARTY_MARIO)
            sprite_set_action(obj, PIRANHA_PLANT_LUNGES_AT_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, PIRANHA_PLANT_LUNGES_AT_LUIGI, SAME_SPRITE, 0);

        obj->state = piranha_plant_spit_shoot;
    }
}

static void piranha_plant_spit_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* On the straight line from (dx, dy) over the target until it is off the screen. */
static void piranha_ball_fly(Actor *obj)
{
    obj->sprite->rotation += 0x1600;
    s32 newX = obj->pos.x - 0x280;
    obj->pos.x = newX;
    obj->pos.y = ((newX - obj->dx * ONE_PIXEL) * obj->targetY) / obj->targetX + obj->dy * ONE_PIXEL;

    /* a position against a number of pixels: true as soon as it is at the left edge */
    if (newX < -32)
        actor_release(obj);
}

static void piranha_plant_sow_wait(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_STANDS, SAME_SPRITE, 0);
        obj->state = piranha_plant_sow_grow;
    }
}
