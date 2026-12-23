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
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The action shows who it aims at: 3 to 5 for Mario, 7 to 9 for Luigi. */
void piranha_plant_spit_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        play_sound(0, -1);
        if (obj->work.aim.variant == 0)
            play_sound(SE_WIND_UP, -1);
        else
            play_sound(SE_WIND_UP, -1);
        switch (obj->work.aim.hero & 1)
        {
        case 0:
            sprite_set_action(obj, 3, 0, 0);
            obj->timer = 4;
            break;
        case 1:
            sprite_set_action(obj, 7, 0, 0);
            obj->timer = 4;
            break;
        }
        obj->state = piranha_plant_spit_aim;
    }
}

/* aim.hero 2 to 4: at the upper, middle or lower left of the field instead of a hero. */
void piranha_plant_spit_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        play_sound(0, -1);
        effect_spawn_at(0xC7F, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ), obj);
        if (obj->work.aim.hero == 0)
            sprite_set_action(obj, 5, 0, 0);
        else
            sprite_set_action(obj, 9, 0, 0);
        if (obj->work.aim.variant == 0)
            shot = actor_spawn(obj->part, 0x40CB, TO_PIXELS(obj->baseX) - 0x11, TO_PIXELS(obj->baseY) + 2,
                               TO_PIXELS(obj->baseZ) + 0x13, obj->sprite->oam.flipX, 1);
        else
            shot = actor_spawn(obj->part, 0x40CE, TO_PIXELS(obj->baseX) - 0x11, TO_PIXELS(obj->baseY),
                               TO_PIXELS(obj->baseZ) + 0x13, obj->sprite->oam.flipX, 1);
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
        case 0:
        case 1:
            shot->targetX = obj->target->part->homeX - PIXELS(shot->u.dx);
            shot->targetY = obj->target->part->homeY - PIXELS(shot->dy);
            break;
        case 2:
            shot->targetX = PIXELS(48) - PIXELS(shot->u.dx);
            shot->targetY = PIXELS(48) - PIXELS(shot->dy);
            break;
        case 3:
            shot->targetX = PIXELS(48) - PIXELS(shot->u.dx);
            shot->targetY = PIXELS(104) - PIXELS(shot->dy);
            break;
        default:
            shot->targetX = PIXELS(48) - PIXELS(shot->u.dx);
            shot->targetY = PIXELS(152) - PIXELS(shot->dy);
            break;
        }
        shot->state = piranha_ball_fly;
        obj->state = piranha_plant_spit_end;
        if (obj->work.aim.variant == 0)
            play_sound(SE_FIRE_BALL, -1);
        else
            play_sound(SE_ENEMY_SHOOT, -1);
    }
}

/* Spits a seed at (place.x, place.y); a farther throw is higher. */
void piranha_plant_sow_spit(struct Actor *obj)
{
    struct Actor *child;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 curve;
    s32 half;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        effect_spawn_at(0xC8E, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ), obj);
        child = actor_spawn(obj->part, 0x40CC, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ) + 0x18, obj->sprite->oam.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        SEND_SHOT(child, obj);
        child->handlers[CONTACT_JUMP] = NULL;
        child->handlers[CONTACT_HAMMER] = NULL;
        child->handlers[3] = NULL;
        child->drawGroup = 3;

        /* start in pixels, target 8.8 */
        child->targetX = PIXELS(obj->work.place.x);
        child->targetY = PIXELS(obj->work.place.y);
        ARC_FROM_BASE(child);
        dx = child->targetX - child->baseX;
        dy = child->targetY - child->baseY;
        dist = SQRT(dx * dx + dy * dy);

        /* height = top - curve * (frames from the top)^2 */
        if (dist <= 0x2FFF)
        {
            duration = dist / 0x80;
            half = duration / 2 - 5;
            curve = 0x1E00 / (half * half);
            child->targetZ = 0x1E;
        }
        else
        {
            duration = dist / 0x100;
            half = duration / 2 - 5;
            curve = 0x5000 / (half * half);
            child->targetZ = 0x50;
        }
        SET_ARC(child, curve, duration, dx, dy);
        child->timer = 0;
        child->state = piranha_seed_fly;
        obj->state = piranha_plant_sow_wait;
        play_sound(SE_ENEMY_SPIT, -1);
    }
}

/* The seed has landed: a sprout grows there. */
void piranha_plant_sow_grow(struct Actor *obj)
{
    struct Actor *spawned;

    if (obj->child == NULL)
    {
        play_sound(SE_TAKE_HOLD, -1);
        effect_spawn_at(0xC95, obj->work.place.x, obj->work.place.y + 2, obj->baseZ / 256, obj);
        spawned = actor_spawn(obj->part, 0x4011, obj->work.place.x, obj->work.place.y, obj->baseZ,
                              obj->sprite->oam.flipX, 1);
        sprite_set_action(spawned, 0xC, 0, 0);
        obj->child = spawned;
        obj_child_flags(obj, spawned, 1);
        spawned->onEnd = actor_end_attack;
        spawned->target = obj->target;
        spawned->attack = NULL;
        obj->timer = 1;
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_seed_fly(struct Actor *obj)
{
    s32 fromPeak;
    s32 drop;

    obj->sprite->rotation += 0x800;
    ARC_MOVE(obj, obj);
    fromPeak = obj->timer + 6;
    fromPeak -= obj->work.arc.frames / 2;
    drop = fromPeak * fromPeak;
    drop = obj->work.arc.curve * drop;
    obj->posZ = drop + PIXELS(obj->targetZ) + PIXELS(obj->dh);
    obj->timer++;
    if (obj->posZ <= 0x3FF)
    {
        obj->timer = -1;
        actor_release(obj);
    }
}

void piranha_plant_sow_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = piranha_plant_sow_grow;
    }
}

/* On the straight line from (dx, dy) over the target until it is off the screen. */
void piranha_ball_fly(struct Actor *obj)
{
    s32 newX;

    obj->sprite->rotation += 0x1600;
    newX = obj->posX - 0x280;
    obj->posX = newX;
    obj->posY = ((newX - PIXELS(obj->u.dx)) * obj->targetY) / obj->targetX + PIXELS(obj->dy);
    if (newX < -0x20)
        actor_release(obj);
}

void piranha_plant_spit_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_plant_spit_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        if ((obj->work.aim.hero & 1) == 0)
            sprite_set_action(obj, 4, 0, 0);
        else
            sprite_set_action(obj, 8, 0, 0);
        obj->state = piranha_plant_spit_shoot;
    }
}

s32 piranha_plant_spark_at_row(struct Actor *obj)
{
    if ((u32)obj->work.aim.hero > 2)
        obj->work.aim.hero = 2;
    else
        obj->work.aim.hero += 2;
    obj->work.aim.variant = 1;
    obj->state = piranha_plant_spit_start;
    return 1;
}

s32 piranha_plant_spark(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->work.aim.variant = 1;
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
        obj->work.aim.hero += 2;
    obj->work.aim.variant = 0;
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
    obj->work.aim.variant = 0;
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
        sprite_set_action(obj, 0xA, 0, 0);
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
        case 0:
            sprite_set_action(obj, 2, 0, 0);
            break;
        case 1:
            sprite_set_action(obj, 6, 0, 0);
            break;
        }
        obj->state = piranha_plant_spit_inhale;
    }
}
