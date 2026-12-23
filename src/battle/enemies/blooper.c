/* Attack of the Blooper: it dives at the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/blooper.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* A bubble that rises */
#define EFFECT_BLOOPER_STROKE 0x1071

enum BlooperAction
{
    BLOOPER_FLOATS = 0,
    BLOOPER_BLINKS = 2,
    BLOOPER_DRAWS_ARMS_IN = 3, /* and stretches them out again */
    BLOOPER_STROKES = 4,
    BLOOPER_SINKS = 5,
    BLOOPER_SWIMS_HOME = 6, /* lies on its side */
    BLOOPER_ARRIVES = 7
};

/* Up and a third of the way to the hero. */
void blooper_dive_stroke_1(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_ENEMY_SWIM, -1);
        target = obj->target;
        MOVE_TO(obj, target->part->homeX + (PIXELS(obj->work.place.x) - target->part->homeX) * 2 / 3,
                target->part->homeY + (PIXELS(obj->work.place.y) - target->part->homeY) * 2 / 3,
                PIXELS(obj->work.place.z + 48), 0x380);
        sprite_set_action(obj, BLOOPER_STROKES, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(EFFECT_BLOOPER_STROKE, BASE_PX(obj), obj);
        obj->state = blooper_dive_sink_1;
    }
}

/* Two thirds of the way. */
void blooper_dive_stroke_2(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->flags.animDone)
    {
        sound_stop_song(SE_ENEMY_SWIM);
        play_sound(SE_ENEMY_SWIM, -1);
        target = obj->target;
        MOVE_TO(obj, target->part->homeX + (PIXELS(obj->work.place.x) - target->part->homeX) / 3,
                target->part->homeY + (PIXELS(obj->work.place.y) - target->part->homeY) / 3,
                PIXELS(obj->work.place.z + 48), 0x380);
        sprite_set_action(obj, BLOOPER_STROKES, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(EFFECT_BLOOPER_STROKE, BASE_PX(obj), obj);
        obj->state = blooper_dive_sink_2;
    }
}

/* From here on it can touch a hero who jumps. */
void blooper_dive_sink_2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->baseX, obj->baseY, obj->baseZ - PIXELS(48), 0x280);
        sprite_set_action(obj, BLOOPER_SINKS, 0, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = blooper_dive_touch;
        obj->touchFlags.skipHurt = 1;
        obj->timer = 0;
        obj->work.place.moved = 0;
        obj->state = blooper_dive_wind_up_3;
    }
}

/* Above the hero, higher when it has seen the hero jump. */
void blooper_dive_stroke_3(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->flags.animDone)
    {
        sound_stop_song(SE_ENEMY_SWIM);
        play_sound(SE_ENEMY_SWIM, -1);
        target = obj->target;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;
        if (obj->work.place.moved == 0)
            obj->targetZ = PIXELS(obj->work.place.z + 48);
        else
            obj->targetZ = PIXELS(obj->work.place.z + 72);
        START_MOVE(obj, 0x380);
        sprite_set_action(obj, BLOOPER_STROKES, 0, 0);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(EFFECT_BLOOPER_STROKE, BASE_PX(obj), obj);
        obj->state = blooper_dive_drop;
    }
}

void blooper_dive_drop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SWIM);
        play_sound(SE_ENEMY_SWIM, -1);
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        if (obj->timer == 0)
            obj->targetZ = obj->baseZ - PIXELS(80);
        else
            obj->targetZ = obj->baseZ - PIXELS(96);
        START_MOVE(obj, 0x280);
        sprite_set_action(obj, BLOOPER_SINKS, 0, 0);
        obj->state = blooper_dive_return;
    }
}

void blooper_dive_return(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, PIXELS(obj->work.place.x), PIXELS(obj->work.place.y), PIXELS(obj->work.place.z), 0x300);
        sprite_set_action(obj, BLOOPER_SWIMS_HOME, 0, 0);
        obj->sprite->oam.flipX = 0;
        obj->state = blooper_dive_land;
    }
}

s32 blooper_dive_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, partner, kind);
    obj->motionLeft = 0;
    obj->state = blooper_dive_return;
    return 0;
}

void blooper_dive_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BLOOPER_ARRIVES, 0, 0);
        obj->state = blooper_dive_end;
    }
}

/* Notes in place.moved whether the hero has jumped, and in timer how long it took. */
void blooper_dive_wind_up_3(struct Actor *obj)
{
    if ((u16)obj->timer <= 0x3FFF && obj->target->baseZ > 0)
        obj->work.place.moved = 1;
    obj->timer++;
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BLOOPER_DRAWS_ARMS_IN, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = blooper_dive_stroke_3;
    }
}

void blooper_dive_sink_1(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->baseX, obj->baseY, obj->baseZ - PIXELS(48), 0x280);
        sprite_set_action(obj, BLOOPER_SINKS, 0, 0);
        obj->state = blooper_dive_wind_up_2;
    }
}

/* The Blooper's attack: swims to the hero in three strokes, sinking after each, and drops on it. Its place on
 * the field is kept in work.place. */
s32 blooper_dive(struct Actor *obj)
{
    obj->work.place.x = TO_PIXELS(obj->baseX);
    obj->work.place.y = TO_PIXELS(obj->baseY);
    obj->work.place.z = TO_PIXELS(obj->baseZ);
    obj->state = blooper_dive_start;
    return 1;
}

void blooper_dive_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BLOOPER_FLOATS, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void blooper_dive_wind_up_2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BLOOPER_DRAWS_ARMS_IN, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = blooper_dive_stroke_2;
    }
}

void blooper_dive_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, BLOOPER_BLINKS, 0, 0);
        obj->state = blooper_dive_wind_up_1;
    }
}

void blooper_dive_wind_up_1(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BLOOPER_DRAWS_ARMS_IN, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = blooper_dive_stroke_1;
    }
}
