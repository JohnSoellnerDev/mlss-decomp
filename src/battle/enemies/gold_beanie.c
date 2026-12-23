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
#include "struct/sprite.h"
#include "system/sound.h"

#define SE_GOLD_BEANIE_FLEES 0x82

/* This far to the right on the screen it is out of sight. */
#define FLEE_SCREEN_X (SCREEN_WIDTH + 32)

void gold_beanie_flee_run(struct Actor *obj)
{
    s32 dist;

    battle_allow_dodge(0);
    sprite_set_action(obj, BEANIE_WALKS, 0, 0);
    sprite_toggle_flip_x(obj->sprite);
    play_sound(SE_GOLD_BEANIE_FLEES, -1);
    if (RANDOM(1) != 0)
    {
        obj->state = gold_beanie_flee_part_way;
    }
    else
    {
        struct ActorPart *part = obj->part;
        s32 screenX = TO_PIXELS(part->homeX);
        s32 screenY = TO_PIXELS(part->homeY);
        s32 screenH = TO_PIXELS(part->homeZ);

        world_to_screen(&screenX, &screenY, &screenH, 0);
        dist = FLEE_SCREEN_X - screenX;
        MOVE_TO(obj, obj->part->homeX + PIXELS(dist), obj->part->homeY, obj->part->homeZ, 0x400);
        obj->state = gold_beanie_flee_gone;
    }
}

void gold_beanie_flee_part_way(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    s32 screenX = TO_PIXELS(part->homeX);
    s32 screenY = TO_PIXELS(part->homeY);
    s32 screenH = TO_PIXELS(part->homeZ);

    world_to_screen(&screenX, &screenY, &screenH, 0);
    MOVE_TO(obj, obj->part->homeX + PIXELS(RANDOM(SCREEN_WIDTH - screenX)), obj->part->homeY,
            obj->part->homeZ, 0x400);
    obj->state = gold_beanie_flee_taunt;
}

void gold_beanie_flee_on(struct Actor *obj)
{
    s32 dist;

    if (--obj->timer < 0)
    {
        struct ActorPart *part = obj->part;
        s32 screenX = TO_PIXELS(part->homeX);
        s32 screenY = TO_PIXELS(part->homeY);
        s32 screenH = TO_PIXELS(part->homeZ);

        world_to_screen(&screenX, &screenY, &screenH, 0);
        dist = FLEE_SCREEN_X - screenX;
        MOVE_TO(obj, obj->part->homeX + PIXELS(dist), obj->part->homeY, obj->part->homeZ, 0x400);
        sprite_set_action(obj, BEANIE_WALKS, 0, 0);
        obj->state = gold_beanie_flee_gone;
    }
}

void gold_beanie_flee_taunt(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BEANIE_SOMERSAULTS, 0, 0);
        play_sound(SE_ENEMY_HOP, -1);
        obj->timer = 32;
        obj->state = gold_beanie_flee_on;
    }
}

void gold_beanie_flee_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        part_remove(obj->part);
        actor_end_attack(obj);
    }
}

/* It runs off the screen and is out of the battle. */
u32 gold_beanie_flee(struct Actor *obj)
{
    obj->state = gold_beanie_flee_run;
    return 1;
}
