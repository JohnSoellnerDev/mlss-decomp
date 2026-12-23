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
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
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
    EFFECT_PIRANHA_PLANT_SPITS = 0xC7F, /* yellow sparks */
    EFFECT_PIRANHA_PLANT_SPITS_SEED = 0xC8E, /* hot rocks */
    EFFECT_PIRANHA_SEED_LANDS = 0xC95 /* a ring of dust */
};

/* What it spits (work.aim.variant) */
enum PiranhaBall
{
    PIRANHA_FIRE = 0,
    PIRANHA_SPARK = 1
};

/* Where it spits it, instead of at PARTY_MARIO or PARTY_LUIGI (work.aim.hero): across the left of the field */
enum PiranhaAim
{
    PIRANHA_AT_UPPER_ROW = 2,
    PIRANHA_AT_MIDDLE_ROW = 3,
    PIRANHA_AT_LOWER_ROW = 4
};

/* The action shows who it aims at. For a row it is the one for Mario or Luigi in turn. */
void piranha_plant_spit_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(0, -1);
        if (obj->work.aim.variant == PIRANHA_FIRE)
            play_sound(SE_WIND_UP, -1);
        else
            play_sound(SE_WIND_UP, -1);
        switch (obj->work.aim.hero & 1)
        {
        case PARTY_MARIO:
            sprite_set_action(obj, PIRANHA_PLANT_GAPES_AT_MARIO, 0, 0);
            obj->timer = 4;
            break;
        case PARTY_LUIGI:
            sprite_set_action(obj, PIRANHA_PLANT_GAPES_AT_LUIGI, 0, 0);
            obj->timer = 4;
            break;
        }
        obj->state = piranha_plant_spit_aim;
    }
}

void piranha_plant_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        play_sound(0, -1);
        effect_spawn_at(EFFECT_PIRANHA_PLANT_SPITS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, PIRANHA_PLANT_SPITS_AT_MARIO, 0, 0);
        else
            sprite_set_action(obj, PIRANHA_PLANT_SPITS_AT_LUIGI, 0, 0);
        if (obj->work.aim.variant == PIRANHA_FIRE)
            shot = actor_spawn(obj->part, SPRITE_PIRANHA_FIRE_BALL, TO_PIXELS(obj->baseX) - 0x11,
                               TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 0x13,
                               obj->sprite->oam.flipX, 1);
        else
            shot =
                actor_spawn(obj->part, SPRITE_PIRANHA_SPARK_BALL, TO_PIXELS(obj->baseX) - 0x11,
                            TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ) + 0x13, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 1);
        SEND_SHOT(shot, obj);
        shot->handlers[CONTACT_JUMP] = NULL;
        shot->handlers[CONTACT_HAMMER] = NULL;
        shot->handlers[3] = NULL;
        shot->drawGroup = 3;
        /* start point in pixels; targetX/Y become the flight vector (8.8 fixed point) */
        shot->u.dx = TO_PIXELS(shot->baseX);
        shot->dy = TO_PIXELS(shot->baseY);
        switch (obj->work.aim.hero)
        {
        case PARTY_MARIO:
        case PARTY_LUIGI:
            shot->targetX = obj->target->part->homeX - PIXELS(shot->u.dx);
            shot->targetY = obj->target->part->homeY - PIXELS(shot->dy);
            break;
        case PIRANHA_AT_UPPER_ROW:
            shot->targetX = PIXELS(48) - PIXELS(shot->u.dx);
            shot->targetY = PIXELS(48) - PIXELS(shot->dy);
            break;
        case PIRANHA_AT_MIDDLE_ROW:
            shot->targetX = PIXELS(48) - PIXELS(shot->u.dx);
            shot->targetY = PIXELS(104) - PIXELS(shot->dy);
            break;
        default: /* PIRANHA_AT_LOWER_ROW */
            shot->targetX = PIXELS(48) - PIXELS(shot->u.dx);
            shot->targetY = PIXELS(152) - PIXELS(shot->dy);
            break;
        }
        shot->state = piranha_ball_fly;
        obj->state = piranha_plant_spit_end;
        if (obj->work.aim.variant == PIRANHA_FIRE)
            play_sound(SE_FIRE_BALL, -1);
        else
            play_sound(SE_ENEMY_SHOOT, -1);
    }
}

/* Spits a seed at (place.x, place.y); a farther throw is higher. */
void piranha_plant_sow_spit(struct Actor *obj)
{
    struct Actor *seed;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 curve;
    s32 half;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_SPITS_SEED, 0, 0);
        effect_spawn_at(EFFECT_PIRANHA_PLANT_SPITS_SEED, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ), obj);
        seed = actor_spawn(obj->part, SPRITE_PIRANHA_SEED, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                           TO_PIXELS(obj->baseZ) + 0x18, obj->sprite->oam.flipX, 1);
        obj->child = seed;
        obj_child_flags(obj, seed, 1);
        SEND_SHOT(seed, obj);
        seed->handlers[CONTACT_JUMP] = NULL;
        seed->handlers[CONTACT_HAMMER] = NULL;
        seed->handlers[3] = NULL;
        seed->drawGroup = 3;

        /* start in pixels, target 8.8 */
        seed->targetX = PIXELS(obj->work.place.x);
        seed->targetY = PIXELS(obj->work.place.y);
        ARC_FROM_BASE(seed);
        dx = seed->targetX - seed->baseX;
        dy = seed->targetY - seed->baseY;
        dist = SQRT(dx * dx + dy * dy);

        /* height = targetZ - curve * (frames from the top)^2 */
        if (dist < PIXELS(48))
        {
            duration = dist / 0x80;
            half = duration / 2 - 5;
            curve = PIXELS(30) / (half * half);
            seed->targetZ = 30;
        }
        else
        {
            duration = dist / 0x100;
            half = duration / 2 - 5;
            curve = PIXELS(80) / (half * half);
            seed->targetZ = 80;
        }
        SET_ARC(seed, curve, duration, dx, dy);
        seed->timer = 0;
        seed->state = piranha_seed_fly;
        obj->state = piranha_plant_sow_wait;
        play_sound(SE_ENEMY_SPIT, -1);
    }
}

/* The seed has landed: a sprout grows there. */
void piranha_plant_sow_grow(struct Actor *obj)
{
    struct Actor *sprout;

    if (obj->child == NULL)
    {
        play_sound(SE_TAKE_HOLD, -1);
        effect_spawn_at(EFFECT_PIRANHA_SEED_LANDS, obj->work.place.x, obj->work.place.y + 2,
                        TO_PIXELS(obj->baseZ), obj);
        sprout = actor_spawn(obj->part, SPRITE_PIRANHA_PLANT, obj->work.place.x, obj->work.place.y,
                             obj->baseZ, obj->sprite->oam.flipX, 1);
        sprite_set_action(sprout, PIRANHA_PLANT_SPROUT, 0, 0);
        obj->child = sprout;
        obj_child_flags(obj, sprout, 1);
        sprout->onEnd = actor_end_attack;
        sprout->target = obj->target;
        sprout->attack = NULL;
        obj->timer = 1;
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_seed_fly(struct Actor *obj)
{
    s32 fromPeak;
    s32 drop;

    obj->sprite->rotation += ANGLE_TO_SPIN(8);
    ARC_MOVE(obj, obj);
    fromPeak = obj->timer + 6;
    fromPeak -= obj->work.arc.frames / 2;
    drop = fromPeak * fromPeak;
    drop = obj->work.arc.curve * drop;
    obj->posZ = drop + PIXELS(obj->targetZ) + PIXELS(obj->dh);
    obj->timer++;
    if (obj->posZ < PIXELS(4))
    {
        obj->timer = -1;
        actor_release(obj);
    }
}

void piranha_plant_sow_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_STANDS, 0, 0);
        obj->state = piranha_plant_sow_grow;
    }
}

/* On the straight line from (dx, dy) over the target until it is off the screen. */
void piranha_ball_fly(struct Actor *obj)
{
    s32 newX;

    obj->sprite->rotation += ANGLE_TO_SPIN(22);
    newX = obj->posX - 0x280;
    obj->posX = newX;
    obj->posY = ((newX - PIXELS(obj->u.dx)) * obj->targetY) / obj->targetX + PIXELS(obj->dy);
    /* a position against a number of pixels: true as soon as it is at the left edge */
    if (newX < -0x20)
        actor_release(obj);
}

void piranha_plant_spit_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, PIRANHA_PLANT_STANDS, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_plant_spit_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if ((obj->work.aim.hero & 1) == PARTY_MARIO)
            sprite_set_action(obj, PIRANHA_PLANT_LUNGES_AT_MARIO, 0, 0);
        else
            sprite_set_action(obj, PIRANHA_PLANT_LUNGES_AT_LUIGI, 0, 0);
        obj->state = piranha_plant_spit_shoot;
    }
}

s32 piranha_plant_spark_at_row(struct Actor *obj)
{
    if ((u32)obj->work.aim.hero > 2)
        obj->work.aim.hero = 2;
    else
        obj->work.aim.hero += PIRANHA_AT_UPPER_ROW;
    obj->work.aim.variant = PIRANHA_SPARK;
    obj->state = piranha_plant_spit_start;
    return 1;
}

s32 piranha_plant_spark(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->work.aim.variant = PIRANHA_SPARK;
    obj->state = piranha_plant_spit_start;
    return 1;
}

/* Lets the sprout wither. */
s32 piranha_plant_clear_sprout(struct Actor *obj)
{
    obj->state = piranha_plant_clear_sprout_now;
    return 1;
}

/* Spits past the heroes: attack parameter 0 to 2 is the row. */
s32 piranha_plant_fire_at_row(struct Actor *obj)
{
    if ((u32)obj->work.aim.hero > 2)
        obj->work.aim.hero = 2;
    else
        obj->work.aim.hero += PIRANHA_AT_UPPER_ROW;
    obj->work.aim.variant = PIRANHA_FIRE;
    obj->state = piranha_plant_spit_start;
    return 1;
}

/* Spits a seed that grows into another Piranha Plant. */
s32 piranha_plant_sow(struct Actor *obj)
{
    obj->state = piranha_plant_sow_start;
    return 1;
}

/* The red Piranha Plant spits a fireball at the hero, the blue one (piranha_plant_spark) a ball of
 * lightning. */
s32 piranha_plant_fire(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->work.aim.variant = PIRANHA_FIRE;
    obj->state = piranha_plant_spit_start;
    return 1;
}

void piranha_plant_clear_sprout_now(struct Actor *obj)
{
    if (obj->child != NULL)
        actor_release(obj->child);
    obj->state = enemy_go_home_when_there;
}

void piranha_plant_sow_start(struct Actor *obj)
{
    if (obj->child != NULL)
    {
        obj->state = enemy_go_home_when_there;
    }
    else if (is_unpacking() == 0)
    {
        sprite_set_action(obj, PIRANHA_PLANT_FETCHES_SEED, 0, 0);
        obj->state = piranha_plant_sow_spit;
    }
}

void piranha_plant_spit_start(struct Actor *obj)
{
    if (obj->child != NULL)
        actor_release(obj->child);
    if (is_unpacking() == 0)
    {
        switch (obj->work.aim.hero & 1)
        {
        case PARTY_MARIO:
            sprite_set_action(obj, PIRANHA_PLANT_AIMS_AT_MARIO, 0, 0);
            break;
        case PARTY_LUIGI:
            sprite_set_action(obj, PIRANHA_PLANT_AIMS_AT_LUIGI, 0, 0);
            break;
        }
        obj->state = piranha_plant_spit_inhale;
    }
}
