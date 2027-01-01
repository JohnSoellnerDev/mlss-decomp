/* Attack of Cackletta in her first battle: lightning on one hero after the other. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "system/interwork_glue.h"
#include "battle/damage.h"
#include "battle/enemies/cackletta.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/bros_attack.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void cackletta_thunder_flash(Actor *obj);
static void cackletta_thunder_point(Actor *obj);
static void cackletta_thunder_strike(Actor *obj);
static void cackletta_thunder_end(Actor *obj);
static void thunder_second_start(Actor *obj);

static void cackletta_thunder_start(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *hero = obj->target;

    if (obj->work[THUNDER_WIND_UP] != 0)
    {
        if (hero == mario)
        {
            sprite_set_action(obj, CACKLETTA_WINDS_UP_MARIO, SPRITE_CACKLETTA_FRONT, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
        }
        else
        {
            sprite_set_action(obj, CACKLETTA_WINDS_UP_LUIGI, SPRITE_CACKLETTA_FRONT, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
        }
    }

    effect_spawn_at(EFFECT_THUNDER_POINT, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                    obj->pos.z / ONE_PIXEL, obj);
    obj->state = cackletta_thunder_point;
}

/* Cackletta lowers her arm at the hero she aims at, and then she flashes. */
static void cackletta_thunder_lower(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *hero = obj->target;

    if (obj->sprite->animDone)
    {
        if (hero == mario)
        {
            sprite_set_action(obj, CACKLETTA_LOWERS_ARM_MARIO, SPRITE_CACKLETTA_FRONT, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
        }
        else
        {
            sprite_set_action(obj, CACKLETTA_LOWERS_ARM_LUIGI, SPRITE_CACKLETTA_FRONT, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
        }

        /* if she is still up, her path starts over for the flash */
        if (obj->part->hp != 0)
        {
            obj->motionStart = PATH_END;
            obj->progress = 0;
            obj->arrived = 0;
        }

        obj->state = cackletta_thunder_flash;
    }
}

static void cackletta_thunder_flash(Actor *obj)
{
    path_advance_flagged(obj);

    if (obj->arrived)
    {
        effect_spawn_at(EFFECT_THUNDER_FLASH, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);

        if (obj->part->hp != 0)
        {
            obj->motionStart = DIV(PATH_END, 40);
            obj->progress = 0;
            obj->arrived = 0;
        }

        obj->state = cackletta_thunder_strike;
    }
}

/* When Cackletta's path has arrived, a second thunder goes to the other hero, if that hero is still in the
 * battle. */
static void cackletta_thunder_other_hero(Actor *obj)
{
    u8 unused[4];
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = obj->target;

    path_advance_flagged(obj);

    /* she stands again when the pose is done */
    if (obj->sprite->anim != CACKLETTA_STANDS && obj->sprite->animDone)
        sprite_set_action(obj, CACKLETTA_STANDS, SAME_SPRITE, 0);

    if (obj->arrived)
    {
        /* the other hero is the target if he is in the battle */
        if (target == mario && luigi->side == SIDE_HERO)
            target = luigi;
        else if (target == luigi && mario->side == SIDE_HERO)
            target = mario;
        else
            target = NULL;

        if (target != NULL)
        {
            obj->target = target;
            Actor *child = actor_spawn_child(obj, SPRITE_THUNDER, target);
            child->state = thunder_second_start;
            child->state(child);
        }

        /* Cackletta ends her thunder */
        obj->state = cackletta_thunder_end;
    }
}

void cackletta_thunder_both_lower(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CACKLETTA_LOWERS_ARMS_BOTH, SPRITE_CACKLETTA_FRONT, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        if (obj->part->hp != 0)
        {
            obj->motionStart = PATH_END;
            obj->progress = 0;
            obj->arrived = 0;
        }

        obj->state = cackletta_thunder_both_strike;
    }
}

static void thunder_first_vanish(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

static void thunder_second_vanish(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

static void thunder_first_burn(Actor *obj)
{
    Actor *hero = obj->target;

    if (hero->baseZ == 0 && (hero->side == SIDE_HERO && hero->hold == 0))
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, THUNDER_FADES, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = thunder_first_vanish;
    }
}

static void thunder_second_burn(Actor *obj)
{
    Actor *hero = obj->target;

    if (hero->baseZ == 0 && (hero->side == SIDE_HERO && hero->hold == 0))
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, THUNDER_FADES, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = thunder_second_vanish;
    }
}

static void thunder_first_strike(Actor *obj)
{
    Actor *hero = obj->target;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, THUNDER_STRIKES, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        effect_spawn_at(EFFECT_THUNDER_STRIKES, hero->pos.x / ONE_PIXEL, hero->pos.y / ONE_PIXEL, 0, hero);
        obj->state = thunder_first_burn;
    }
}

static void thunder_second_strike(Actor *obj)
{
    Actor *hero = obj->target;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, THUNDER_STRIKES, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        effect_spawn_at(EFFECT_THUNDER_STRIKES, hero->pos.x / ONE_PIXEL, hero->pos.y / ONE_PIXEL, 0, hero);
        obj->state = thunder_second_burn;
    }
}

static void thunder_first_appear(Actor *obj)
{
    obj->pos.y += ONE_PIXEL;
    obj->pos.z = 38 * ONE_PIXEL;
    sprite_set_action(obj, THUNDER_COMES_DOWN, SPRITE_THUNDER, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    play_sound(SE_THUNDER_HOLE, -1);
    obj->state = thunder_first_strike;
}

static void thunder_second_appear(Actor *obj)
{
    path_advance_flagged(obj);

    if (obj->arrived)
    {
        sprite_set_action(obj, THUNDER_COMES_DOWN, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SE_THUNDER_HOLE, -1);
        obj->state = thunder_second_strike;
    }
}

/* The argument: whether she raises her arm first. */
bool cackletta_thunder(Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_thunder_start;
    obj->motionSpeed = 0x100;
    return true;
}

static void cackletta_thunder_point(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *hero = obj->target;

    if (obj->work[THUNDER_WIND_UP] == 0 || obj->sprite->animDone)
    {
        play_sound(SE_LANDING, -1);

        if (hero == mario)
        {
            sprite_set_action(obj, CACKLETTA_POINTS_AT_MARIO, SPRITE_CACKLETTA_FRONT, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
            obj->state = cackletta_thunder_lower;
        }
        else
        {
            sprite_set_action(obj, CACKLETTA_POINTS_AT_LUIGI, SPRITE_CACKLETTA_FRONT, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
            obj->state = cackletta_thunder_lower;
        }
    }
}

static void cackletta_thunder_strike(Actor *obj)
{
    Actor *hero = obj->target;

    path_advance_flagged(obj);

    if (obj->arrived)
    {
        Actor *child = actor_spawn_child(obj, SPRITE_THUNDER, hero);

        child->state = thunder_first_appear;
        child->state(child);

        if (obj->part->hp != 0)
        {
            obj->motionStart = PATH_END;
            obj->progress = 0;
            obj->arrived = 0;
        }

        obj->state = cackletta_thunder_other_hero;
    }
}

static void cackletta_thunder_end(Actor *obj)
{
    if (obj->sprite->anim != CACKLETTA_STANDS)
    {
        if (!obj->sprite->animDone)
            return;

        sprite_set_action(obj, CACKLETTA_STANDS, SAME_SPRITE, 0);
    }

    if (obj->child == NULL)
        obj->state = NULL;
}

static void thunder_second_start(Actor *obj)
{
    obj->pos.y += ONE_PIXEL;
    obj->pos.z = 38 * ONE_PIXEL;

    if (obj->part->hp != 0)
    {
        obj->motionStart = DIV(PATH_END, 24);
        obj->progress = 0;
        obj->arrived = 0;
    }

    obj->state = thunder_second_appear;
}
