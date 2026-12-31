/* Attacks of the Piranha Plants: they spit at the hero. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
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

static void piranha_seed_fly(struct Actor *obj);
static void piranha_plant_spit_start(struct Actor *obj);
static void piranha_plant_sow_start(struct Actor *obj);
static void piranha_plant_clear_sprout_now(struct Actor *obj);
static void piranha_plant_spit_aim(struct Actor *obj);
static void piranha_plant_spit_end(struct Actor *obj);
static void piranha_ball_fly(struct Actor *obj);
static void piranha_plant_sow_wait(struct Actor *obj);

/* The action shows who it aims at. For a row it is the one for Mario or Luigi in turn. */
static void piranha_plant_spit_inhale(struct Actor *obj)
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

static void piranha_plant_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->animDone)
    {
        play_sound(0, -1);
        effect_spawn_at(EFFECT_PIRANHA_PLANT_SPITS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);
        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, PIRANHA_PLANT_SPITS_AT_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, PIRANHA_PLANT_SPITS_AT_LUIGI, SAME_SPRITE, 0);

        if (obj->work[AIM_VARIANT] == PIRANHA_FIRE)
        {
            shot = actor_spawn(obj->part, SPRITE_PIRANHA_FIRE_BALL, TO_PIXELS(obj->baseX) - 17,
                               TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 19, obj->sprite->flipX, 1);
        }
        else
        {
            shot = actor_spawn(obj->part, SPRITE_PIRANHA_SPARK_BALL, TO_PIXELS(obj->baseX) - 17,
                               TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ) + 19, obj->sprite->flipX, 1);
        }

        obj->child = shot;
        shot->shadow = 1;

        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;

        contact_list_add_enemy(shot);

        shot->handlers[CONTACT_JUMP] = NULL;
        shot->handlers[CONTACT_HAMMER] = NULL;
        shot->handlers[3] = NULL;
        shot->drawGroup = 3;

        /* start point in pixels; targetX/Y become the flight vector (8.8 fixed point) */
        shot->dx = TO_PIXELS(shot->baseX);
        shot->dy = TO_PIXELS(shot->baseY);

        switch (obj->work[AIM_HERO])
        {
        case PARTY_MARIO:
        case PARTY_LUIGI:
            shot->targetX = obj->target->part->homeX - PIXELS(shot->dx);
            shot->targetY = obj->target->part->homeY - PIXELS(shot->dy);
            break;

        case PIRANHA_AT_UPPER_ROW:
            shot->targetX = PIXELS(48) - PIXELS(shot->dx);
            shot->targetY = PIXELS(48) - PIXELS(shot->dy);
            break;

        case PIRANHA_AT_MIDDLE_ROW:
            shot->targetX = PIXELS(48) - PIXELS(shot->dx);
            shot->targetY = PIXELS(104) - PIXELS(shot->dy);
            break;

        default: /* PIRANHA_AT_LOWER_ROW */
            shot->targetX = PIXELS(48) - PIXELS(shot->dx);
            shot->targetY = PIXELS(152) - PIXELS(shot->dy);
            break;
        }

        shot->state = piranha_ball_fly;
        obj->state = piranha_plant_spit_end;

        if (obj->work[AIM_VARIANT] == PIRANHA_FIRE)
            play_sound(SE_FIRE_BALL, -1);
        else
            play_sound(SE_ENEMY_SHOOT, -1);
    }
}

/* Spits a seed at (place.x, place.y); a farther throw is higher. */
static void piranha_plant_sow_spit(struct Actor *obj)
{
    struct Actor *seed;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 curve;
    s32 half;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_SPITS_SEED, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_PIRANHA_PLANT_SPITS_SEED, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);

        seed = actor_spawn(obj->part, SPRITE_PIRANHA_SEED, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                           TO_PIXELS(obj->baseZ) + 24, obj->sprite->flipX, 1);
        obj->child = seed;
        seed->shadow = 1;

        seed->hitOnce = obj->hitOnce;
        seed->skipHurt = obj->skipHurt;
        seed->onEnd = actor_end_attack;
        seed->attack = obj->attack;
        seed->target = obj->target;

        contact_list_add_enemy(seed);

        seed->handlers[CONTACT_JUMP] = NULL;
        seed->handlers[CONTACT_HAMMER] = NULL;
        seed->handlers[3] = NULL;
        seed->drawGroup = 3;

        /* start in pixels, target 8.8 */
        seed->targetX = PIXELS(obj->work[PLACE_X]);
        seed->targetY = PIXELS(obj->work[PLACE_Y]);

        seed->dx = TO_PIXELS(seed->baseX);
        seed->dy = TO_PIXELS(seed->baseY);
        seed->dh = TO_PIXELS(seed->baseZ);

        dx = seed->targetX - seed->baseX;
        dy = seed->targetY - seed->baseY;
        dist = SQRT(dx * dx + dy * dy);

        /* height = targetZ - curve * (frames from the top)^2 */
        if (dist < PIXELS(48))
        {
            duration = dist / 128;
            half = duration / 2 - 5;
            curve = PIXELS(30) / (half * half);
            seed->targetZ = 30;
        }
        else
        {
            duration = dist / 256;
            half = duration / 2 - 5;
            curve = PIXELS(80) / (half * half);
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

/* The seed has landed: a sprout grows there. */
static void piranha_plant_sow_grow(struct Actor *obj)
{
    struct Actor *sprout;

    if (obj->child == NULL)
    {
        play_sound(SE_TAKE_HOLD, -1);
        effect_spawn_at(EFFECT_PIRANHA_SEED_LANDS, obj->work[PLACE_X], obj->work[PLACE_Y] + 2,
                        TO_PIXELS(obj->baseZ), obj);

        sprout = actor_spawn(obj->part, SPRITE_PIRANHA_PLANT, obj->work[PLACE_X], obj->work[PLACE_Y],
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

static void piranha_seed_fly(struct Actor *obj)
{
    s32 fromPeak;
    s32 drop;

    obj->sprite->rotation += ANGLE_TO_SPIN(8);
    obj->posX = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dx);
    obj->posY = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dy);

    fromPeak = obj->timer + 6;
    fromPeak -= obj->work[ARC_FRAMES] / 2;
    drop = fromPeak * fromPeak;
    drop = obj->work[ARC_CURVE] * drop;
    obj->posZ = drop + PIXELS(obj->targetZ) + PIXELS(obj->dh);
    obj->timer++;

    if (obj->posZ < PIXELS(4))
    {
        obj->timer = -1;
        actor_release(obj);
    }
}

/* The red Piranha Plant spits a fireball at the hero, the blue one (piranha_plant_spark) a ball of
 * lightning. */
s32 piranha_plant_fire(struct Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->work[AIM_VARIANT] = PIRANHA_FIRE;
    obj->state = piranha_plant_spit_start;

    return 1;
}

/* Spits a seed that grows into another Piranha Plant. */
s32 piranha_plant_sow(struct Actor *obj)
{
    obj->state = piranha_plant_sow_start;
    return 1;
}

/* Spits past the heroes: attack parameter 0 to 2 is the row. */
s32 piranha_plant_fire_at_row(struct Actor *obj)
{
    if (obj->work[AIM_HERO] < 0 || obj->work[AIM_HERO] > 2)
        obj->work[AIM_HERO] = PIRANHA_AT_UPPER_ROW;
    else
        obj->work[AIM_HERO] += PIRANHA_AT_UPPER_ROW;

    obj->work[AIM_VARIANT] = PIRANHA_FIRE;
    obj->state = piranha_plant_spit_start;
    return 1;
}

/* Lets the sprout wither. */
s32 piranha_plant_clear_sprout(struct Actor *obj)
{
    obj->state = piranha_plant_clear_sprout_now;
    return 1;
}

s32 piranha_plant_spark(struct Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->work[AIM_VARIANT] = PIRANHA_SPARK;
    obj->state = piranha_plant_spit_start;

    return 1;
}

s32 piranha_plant_spark_at_row(struct Actor *obj)
{
    if (obj->work[AIM_HERO] < 0 || obj->work[AIM_HERO] > 2)
        obj->work[AIM_HERO] = PIRANHA_AT_UPPER_ROW;
    else
        obj->work[AIM_HERO] += PIRANHA_AT_UPPER_ROW;

    obj->work[AIM_VARIANT] = PIRANHA_SPARK;
    obj->state = piranha_plant_spit_start;
    return 1;
}

static void piranha_plant_spit_start(struct Actor *obj)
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

static void piranha_plant_sow_start(struct Actor *obj)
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

static void piranha_plant_clear_sprout_now(struct Actor *obj)
{
    if (obj->child != NULL)
        actor_release(obj->child);
    obj->state = enemy_go_home_when_there;
}

static void piranha_plant_spit_aim(struct Actor *obj)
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

static void piranha_plant_spit_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_STANDS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* On the straight line from (dx, dy) over the target until it is off the screen. */
static void piranha_ball_fly(struct Actor *obj)
{
    s32 newX;

    obj->sprite->rotation += ANGLE_TO_SPIN(22);
    newX = obj->posX - FIXED(2.5);
    obj->posX = newX;
    obj->posY = ((newX - PIXELS(obj->dx)) * obj->targetY) / obj->targetX + PIXELS(obj->dy);

    /* a position against a number of pixels: true as soon as it is at the left edge */
    if (newX < -32)
        actor_release(obj);
}

static void piranha_plant_sow_wait(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_STANDS, SAME_SPRITE, 0);
        obj->state = piranha_plant_sow_grow;
    }
}
