/* Attack of Cackletta in her first battle: lightning on both heroes at once. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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

/* From the front: thunder and bats */
enum CacklettaAction
{
    CACKLETTA_STANDS = 0,
    CACKLETTA_WINDS_UP_MARIO = 2,  /* laughs */
    CACKLETTA_POINTS_AT_MARIO = 3, /* one arm stretched out */
    CACKLETTA_LOWERS_ARM_MARIO = 4,

    CACKLETTA_WINDS_UP_LUIGI = 5,
    CACKLETTA_POINTS_AT_LUIGI = 6, /* the other arm */
    CACKLETTA_LOWERS_ARM_LUIGI = 7,

    CACKLETTA_WINDS_UP_BOTH = 8,
    CACKLETTA_POINTS_AT_BOTH = 9,
    CACKLETTA_LOWERS_ARMS_BOTH = 10,
    CACKLETTA_WRAPS_UP = 11,
    CACKLETTA_DISSOLVES = 12 /* into bats */
};

enum CacklettaThunderAction
{
    THUNDER_COMES_DOWN = 1,
    THUNDER_STRIKES = 2,
    THUNDER_FADES = 3
};

/* The bats are FX_SPRITE_BAT. */
enum CacklettaSprite
{
    SPRITE_CACKLETTA_SIDE = 0x40BE,
    SPRITE_CACKLETTA_FRONT = 0x40BF,
    SPRITE_HOLE = 0x40C0,
    SPRITE_HOLE_BACK = 0x40C1, /* the half behind the hero who has fallen in */
    SPRITE_THUNDER = 0x40C2
};

enum CacklettaEffect
{
    EFFECT_HOLES_THROWN = 0x11B8,  /* the screen changes its colour, the map shakes */
    EFFECT_THUNDER_POINT = 0x11E6, /* it gets dark */
    EFFECT_THUNDER_FLASH = 0x11F0,
    EFFECT_THUNDER_STRIKES = 0x1202, /* sparks on the ground */
    EFFECT_BATS_SWIRL_UP = 0x1B78,
    EFFECT_HOLES = 0x2C7D /* blue lightning now and then, the map shakes */
};

#define SE_THUNDER_HOLE 0x15D

static void cackletta_thunder_both_start(struct Actor *obj);
static void cackletta_thunder_both_point(struct Actor *obj);
static void cackletta_thunder_both_end(struct Actor *obj);
static void thunder_both_start(struct Actor *obj);
static void thunder_both_appear(struct Actor *obj);
static void thunder_both_vanish(struct Actor *obj);

void cackletta_thunder_both_strike(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *strike;

    path_advance_flagged(obj);
    if (obj->arrived)
    {
        effect_spawn_at(EFFECT_THUNDER_FLASH, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);

        if (mario->side == SIDE_HERO)
        {
            obj->target = mario;
            strike = actor_spawn_child(obj, SPRITE_THUNDER, mario);
            strike->state = thunder_both_start;
            strike->state(strike);
        }

        if (luigi->side == SIDE_HERO)
        {
            obj->target = luigi;
            strike = actor_spawn_child(obj, SPRITE_THUNDER, luigi);
            strike->state = thunder_both_start;
            strike->state(strike);
        }

        obj->state = cackletta_thunder_both_end;
    }
}

/* The argument: whether she raises her arms first. */
u32 cackletta_thunder_both(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_thunder_both_start;
    obj->motionSpeed = 0x100;

    return 1;
}

static void cackletta_thunder_both_start(struct Actor *obj)
{
    if (obj->work[THUNDER_WIND_UP] != 0)
    {
        sprite_set_action(obj, CACKLETTA_WINDS_UP_BOTH, SPRITE_CACKLETTA_FRONT, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
    }

    effect_spawn_at(EFFECT_THUNDER_POINT, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                    obj->pos.z / ONE_PIXEL, obj);
    obj->state = cackletta_thunder_both_point;
}

static void cackletta_thunder_both_point(struct Actor *obj)
{
    if (obj->work[THUNDER_WIND_UP] == 0 || obj->sprite->animDone)
    {
        play_sound(SE_LANDING, -1);
        sprite_set_action(obj, CACKLETTA_POINTS_AT_BOTH, SPRITE_CACKLETTA_FRONT, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = cackletta_thunder_both_lower;
    }
}

static void cackletta_thunder_both_end(struct Actor *obj)
{
    if (obj->sprite->anim != CACKLETTA_STANDS)
    {
        if (!obj->sprite->animDone)
            return;
        sprite_set_action(obj, CACKLETTA_STANDS, SPRITE_CACKLETTA_FRONT, 0);
        obj->sprite->endMode = ANIM_LOOP;
    }

    if (obj->child == NULL)
        obj->state = NULL;
}

static void thunder_both_start(struct Actor *obj)
{
    obj->pos.y += ONE_PIXEL;
    obj->pos.z = 38 * ONE_PIXEL;

    if (obj->part->hp != 0)
    {
        obj->motionStart = DIV(PATH_END, 40);
        obj->progress = 0;
        obj->arrived = 0;
    }

    obj->state = thunder_both_appear;
}

static void thunder_both_appear(struct Actor *obj)
{
    path_advance_flagged(obj);
    if (obj->arrived)
    {
        sprite_set_action(obj, THUNDER_COMES_DOWN, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        play_sound(SE_THUNDER_HOLE, -1);
        obj->state = thunder_both_strike;
    }
}

static void thunder_both_burn(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, THUNDER_FADES, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = thunder_both_vanish;
    }
}

static void thunder_both_vanish(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

void thunder_both_strike(struct Actor *obj)
{
    struct Actor *hero = obj->target;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, THUNDER_STRIKES, SPRITE_THUNDER, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        effect_spawn_at(EFFECT_THUNDER_STRIKES, hero->pos.x / ONE_PIXEL, hero->pos.y / ONE_PIXEL, 0, hero);
        if (hero->baseZ == 0 && (hero->side == SIDE_HERO && hero->hold == 0))
            enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        obj->state = thunder_both_burn;
    }
}
