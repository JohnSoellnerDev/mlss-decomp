/* The Gold Beanie runs away. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/enemies/gold_beanie.h"
#include "battle/enemies/goomba_and_others.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SE_GOLD_BEANIE_FLEES 0x82

/* This far to the right on the screen it is out of sight. */
#define FLEE_SCREEN_X (SCREEN_WIDTH + 32)

static void gold_beanie_flee_part_way(Actor *obj);
static void gold_beanie_flee_gone(Actor *obj);
static void gold_beanie_flee_taunt(Actor *obj);

/* The Gold Beanie flees: it runs away, either part of the way or to a point at the side of the screen. */
static void gold_beanie_flee_run(Actor *obj)
{
    battle_allow_dodge(0);
    sprite_set_action(obj, BEANIE_WALKS, SAME_SPRITE, 0);
    obj->sprite->flipX ^= 1;
    play_sound(SE_GOLD_BEANIE_FLEES, -1);

    /* a random choice decides how far it runs */
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = gold_beanie_flee_part_way;
    }
    else
    {
        s32 screenX = obj->part->homeX / ONE_PIXEL;
        s32 screenY = obj->part->homeY / ONE_PIXEL;
        s32 screenH = obj->part->homeZ / ONE_PIXEL;

        world_to_screen(&screenX, &screenY, &screenH, 0);
        s32 dist = FLEE_SCREEN_X - screenX;
        obj->targetX = obj->part->homeX + dist * ONE_PIXEL;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        /* the beanie runs to the flee point at the side of the screen */
        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = gold_beanie_flee_gone;
    }
}

static void gold_beanie_flee_part_way(Actor *obj)
{
    s32 screenX = obj->part->homeX / ONE_PIXEL;
    s32 screenY = obj->part->homeY / ONE_PIXEL;
    s32 screenH = obj->part->homeZ / ONE_PIXEL;

    world_to_screen(&screenX, &screenY, &screenH, 0);
    obj->targetX = obj->part->homeX + rand_below(SCREEN_WIDTH - screenX, mt19937_next()) * ONE_PIXEL;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;

    obj->arrived = 1;
    obj->motionSpeed = 0x400;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = gold_beanie_flee_taunt;
}

static void gold_beanie_flee_on(Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 screenX = obj->part->homeX / ONE_PIXEL;
        s32 screenY = obj->part->homeY / ONE_PIXEL;
        s32 screenH = obj->part->homeZ / ONE_PIXEL;

        world_to_screen(&screenX, &screenY, &screenH, 0);
        s32 dist = FLEE_SCREEN_X - screenX;
        obj->targetX = obj->part->homeX + dist * ONE_PIXEL;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x400;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, BEANIE_WALKS, SAME_SPRITE, 0);
        obj->state = gold_beanie_flee_gone;
    }
}

/* It runs off the screen and is out of the battle. */
bool gold_beanie_flee(Actor *obj)
{
    obj->state = gold_beanie_flee_run;
    return true;
}

static void gold_beanie_flee_gone(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        part_remove(obj->part);
        actor_end_attack(obj);
    }
}

static void gold_beanie_flee_taunt(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BEANIE_SOMERSAULTS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_HOP, -1);
        obj->timer = 32;
        obj->state = gold_beanie_flee_on;
    }
}
