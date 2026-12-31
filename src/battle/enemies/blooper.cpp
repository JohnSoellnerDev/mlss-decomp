/* Attack of the Blooper: it dives at the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/blooper.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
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

static void blooper_dive_sink_2(struct Actor *obj);
static void blooper_dive_drop(struct Actor *obj);
static void blooper_dive_start(struct Actor *obj);
static void blooper_dive_wind_up_1(struct Actor *obj);
static void blooper_dive_sink_1(struct Actor *obj);
static void blooper_dive_wind_up_2(struct Actor *obj);
static void blooper_dive_wind_up_3(struct Actor *obj);
static void blooper_dive_end(struct Actor *obj);
static s32 blooper_dive_touch(struct Actor *obj, struct Actor *partner, s32 face);
static void blooper_dive_return(struct Actor *obj);

/* Starts the way to the target point with a stroke */
static void blooper_stroke(struct Actor *obj)
{
    obj->arrived = 1;
    obj->motionSpeed = 0x380;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, BLOOPER_STROKES, SAME_SPRITE, 0);
    obj->sprite->animSpeed = 16;
    effect_spawn_at(EFFECT_BLOOPER_STROKE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
}

/* Up and a third of the way to the hero. */
static void blooper_dive_stroke_1(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->animDone)
    {
        play_sound(SE_ENEMY_SWIM, -1);
        target = obj->target;

        obj->targetX = target->part->homeX + (obj->work[PLACE_X] * ONE_PIXEL - target->part->homeX) * 2 / 3;
        obj->targetY = target->part->homeY + (obj->work[PLACE_Y] * ONE_PIXEL - target->part->homeY) * 2 / 3;
        obj->targetZ = (obj->work[PLACE_Z] + 48) * ONE_PIXEL;

        blooper_stroke(obj);

        obj->state = blooper_dive_sink_1;
    }
}

/* Two thirds of the way. */
static void blooper_dive_stroke_2(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->animDone)
    {
        sound_stop_song(SE_ENEMY_SWIM);
        play_sound(SE_ENEMY_SWIM, -1);
        target = obj->target;

        obj->targetX = target->part->homeX + (obj->work[PLACE_X] * ONE_PIXEL - target->part->homeX) / 3;
        obj->targetY = target->part->homeY + (obj->work[PLACE_Y] * ONE_PIXEL - target->part->homeY) / 3;
        obj->targetZ = (obj->work[PLACE_Z] + 48) * ONE_PIXEL;

        blooper_stroke(obj);

        obj->state = blooper_dive_sink_2;
    }
}

/* From here on it can touch a hero who jumps. */
static void blooper_dive_sink_2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ - 48 * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, BLOOPER_SINKS, SAME_SPRITE, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = blooper_dive_touch;
        obj->skipHurt = 1;
        obj->timer = 0;
        obj->work[PLACE_MOVED] = 0;

        obj->state = blooper_dive_wind_up_3;
    }
}

/* Above the hero, higher when it has seen the hero jump. */
static void blooper_dive_stroke_3(struct Actor *obj)
{
    struct Actor *target;

    if (obj->sprite->animDone)
    {
        sound_stop_song(SE_ENEMY_SWIM);
        play_sound(SE_ENEMY_SWIM, -1);
        target = obj->target;
        obj->targetX = target->part->homeX;
        obj->targetY = target->part->homeY;

        if (obj->work[PLACE_MOVED] == 0)
            obj->targetZ = (obj->work[PLACE_Z] + 48) * ONE_PIXEL;
        else
            obj->targetZ = (obj->work[PLACE_Z] + 72) * ONE_PIXEL;

        blooper_stroke(obj);

        obj->state = blooper_dive_drop;
    }
}

static void blooper_dive_drop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_SWIM);
        play_sound(SE_ENEMY_SWIM, -1);
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;

        if (obj->timer == 0)
            obj->targetZ = obj->baseZ - 80 * ONE_PIXEL;
        else
            obj->targetZ = obj->baseZ - 96 * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, BLOOPER_SINKS, SAME_SPRITE, 0);
        obj->state = blooper_dive_return;
    }
}

/* The Blooper's attack: swims to the hero in three strokes, sinking after each, and drops on it. Its place on
 * the field is kept in work.place. */
s32 blooper_dive(struct Actor *obj)
{
    obj->work[PLACE_X] = obj->baseX / ONE_PIXEL;
    obj->work[PLACE_Y] = obj->baseY / ONE_PIXEL;
    obj->work[PLACE_Z] = obj->baseZ / ONE_PIXEL;
    obj->state = blooper_dive_start;

    return 1;
}

static void blooper_dive_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, BLOOPER_BLINKS, SAME_SPRITE, 0);
        obj->state = blooper_dive_wind_up_1;
    }
}

static void blooper_dive_wind_up_1(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BLOOPER_DRAWS_ARMS_IN, SAME_SPRITE, 0);
        obj->sprite->animSpeed = 16;
        obj->state = blooper_dive_stroke_1;
    }
}

static void blooper_dive_sink_1(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ - 48 * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, BLOOPER_SINKS, SAME_SPRITE, 0);
        obj->state = blooper_dive_wind_up_2;
    }
}

static void blooper_dive_wind_up_2(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BLOOPER_DRAWS_ARMS_IN, SAME_SPRITE, 0);
        obj->sprite->animSpeed = 16;
        obj->state = blooper_dive_stroke_2;
    }
}

/* Notes in place.moved whether the hero has jumped, and in timer how long it took. */
static void blooper_dive_wind_up_3(struct Actor *obj)
{
    if (obj->timer >= 0 && obj->timer < 0x4000 && obj->target->baseZ > 0)
        obj->work[PLACE_MOVED] = 1;
    obj->timer++;

    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BLOOPER_DRAWS_ARMS_IN, SAME_SPRITE, 0);
        obj->sprite->animSpeed = 16;
        obj->state = blooper_dive_stroke_3;
    }
}

static void blooper_dive_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, BLOOPER_ARRIVES, SAME_SPRITE, 0);
        obj->state = blooper_dive_end;
    }
}

static void blooper_dive_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BLOOPER_FLOATS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 blooper_dive_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    enemy_attack_hit(obj, partner, face);
    obj->motionLeft = 0;
    obj->state = blooper_dive_return;

    return 0;
}

static void blooper_dive_return(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->targetX = obj->work[PLACE_X] * ONE_PIXEL;
        obj->targetY = obj->work[PLACE_Y] * ONE_PIXEL;
        obj->targetZ = obj->work[PLACE_Z] * ONE_PIXEL;

        obj->arrived = 1;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, BLOOPER_SWIMS_HOME, SAME_SPRITE, 0);
        obj->sprite->flipX = 0;
        obj->state = blooper_dive_land;
    }
}
