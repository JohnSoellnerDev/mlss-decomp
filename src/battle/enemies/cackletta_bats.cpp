/* Attack of Cackletta in her first battle: bats that fly in rows. */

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

static void cackletta_bats_send(struct Actor *obj);
static void bat_mario_start(struct Actor *obj);
static void bat_luigi_start(struct Actor *obj);
static void bat_middle_start(struct Actor *obj);
static void cackletta_bats_start(struct Actor *obj);
static void cackletta_bats_dissolve(struct Actor *obj);
static void cackletta_bats_end(struct Actor *obj);
static void bat_mario_hover(struct Actor *obj);
static void bat_mario_near(struct Actor *obj);
static void bat_mario_leave(struct Actor *obj);
static void bat_luigi_hover(struct Actor *obj);
static void bat_luigi_near(struct Actor *obj);
static void bat_luigi_leave(struct Actor *obj);
static void bat_middle_hover(struct Actor *obj);
static void bat_middle_near(struct Actor *obj);
static void bat_middle_dive(struct Actor *obj);
static void bat_middle_leave(struct Actor *obj);

/* vx counts for the bats that fly at Mario, vy for those at Luigi: bats left << 8 | frames to the next. vz is
 * the time to the next bat that flies between them. */
static void cackletta_bats_prepare(struct Actor *obj)
{
    s32 period;
    s32 phase;
    s32 half;
    s32 phaseB;

    if (obj->sprite->animDone)
    {
        sprite_hide(obj->sprite);
        if (obj->part->hp != 0)
        {
            obj->motionStart = DIV(PATH_END, 32);
            obj->progress = 0;
            obj->arrived = 0;
        }

        period = rand_below(20, mt19937_next()) + 70;
        phase = rand_below(period, mt19937_next());
        obj->pos.vx = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        half = period / 2;
        phaseB = phase - half;

        if (phase < half)
            phaseB = phase + half;
        phase = phaseB;
        obj->pos.vy = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        obj->pos.vz = rand_below(15, mt19937_next()) + 35;

        obj->state = cackletta_bats_send;
    }
}

static void cackletta_bats_send(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *shot;
    s32 delay;

    path_advance_flagged(obj);
    if (obj->arrived)
    {
        if (obj->pos.vx & 0xFF)
        {
            obj->pos.vx--;
        }
        else if (obj->pos.vx & 0xFF00)
        {
            obj->pos.vx -= 0x100;

            delay = rand_below(20, mt19937_next()) + 70;
            obj->pos.vx = delay + obj->pos.vx;
            delay = rand_below(15, mt19937_next()) + 35;
            obj->pos.vz = delay + obj->pos.vz;
            obj->target = mario;
            shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_mario_start;
            shot->state(shot);
        }

        if (obj->pos.vy & 0xFF)
        {
            obj->pos.vy--;
        }
        else if (obj->pos.vy & 0xFF00)
        {
            obj->pos.vy -= 0x100;
            delay = rand_below(20, mt19937_next()) + 70;
            obj->pos.vy = delay + obj->pos.vy;
            delay = rand_below(15, mt19937_next()) + 35;
            obj->pos.vz = delay + obj->pos.vz;
            obj->target = luigi;
            shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_luigi_start;
            shot->state(shot);
        }

        if (obj->pos.vz != 0)
        {
            obj->pos.vz -= 1;
        }
        else if (obj->pos.vx != 0 && obj->pos.vy != 0)
        {
            delay = rand_below(15, mt19937_next()) + 35;
            obj->pos.vz = delay + obj->pos.vz;
            obj->target = NULL;
            shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_middle_start;
            shot->state(shot);
        }

        if ((obj->pos.vx | obj->pos.vy | obj->pos.vz) == 0)
            obj->state = cackletta_bats_end;
    }
}

static void bat_mario_start(struct Actor *obj)
{
    obj->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL;
    obj->baseX = obj->pos.x;
    obj->pos.z = 120 * ONE_PIXEL;
    obj->baseZ = 120 * ONE_PIXEL;
    obj->shadow = 1;

    if (obj->part->hp != 0)
    {
        path_set_end_on_screen(obj, 224, 92, 60);
        path_set_speed(obj, 0x140);
    }

    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);

    obj->state = bat_mario_hover;
}

static void bat_mario_dive(struct Actor *obj)
{
    /* Down at the hero it is meant for; without one it only passes. */
    struct Actor *const mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = obj->target;

    path_step(obj);
    if (obj->arrived)
    {
        if (partner != NULL)
            contact_list_add(obj, NULL);

        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 54, 92, 10);
            path_set_speed(obj, 0x2C0);
        }

        obj->state = bat_mario_leave;
    }
}

static void bat_luigi_start(struct Actor *obj)
{
    obj->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL;
    obj->baseX = obj->pos.x;
    obj->pos.z = 120 * ONE_PIXEL;
    obj->baseZ = 120 * ONE_PIXEL;

    if (obj->part->hp != 0)
    {
        path_set_end_on_screen(obj, 210, 124, 60);
        path_set_speed(obj, 0x140);
    }

    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);

    obj->state = bat_luigi_hover;
}

static void bat_luigi_dive(struct Actor *obj)
{
    /* Down at the hero it is meant for; without one it only passes. */
    struct Actor *const luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *partner = obj->target;

    path_step(obj);
    if (obj->arrived)
    {
        if (partner != NULL)
            contact_list_add(obj, NULL);

        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 40, 124, 10);
            path_set_speed(obj, 0x2C0);
        }

        obj->state = bat_luigi_leave;
    }
}

static void bat_middle_start(struct Actor *obj)
{
    obj->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL;
    obj->baseX = obj->pos.x;
    obj->pos.z = 120 * ONE_PIXEL;
    obj->baseZ = 120 * ONE_PIXEL;

    if (obj->part->hp != 0)
    {
        path_set_end_on_screen(obj, 217, 108, 60);
        path_set_speed(obj, 0xC0);
    }

    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);

    obj->state = bat_middle_hover;
}

u32 cackletta_bats(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_bats_start;
    obj->motionSpeed = 0x100;

    return 1;
}

static void cackletta_bats_start(struct Actor *obj)
{
    sprite_set_action(obj, CACKLETTA_WRAPS_UP, SPRITE_CACKLETTA_FRONT, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = cackletta_bats_dissolve;
}

static void cackletta_bats_dissolve(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CACKLETTA_DISSOLVES, SPRITE_CACKLETTA_FRONT, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        play_sound(SE_APPARITION, -1);
        effect_spawn_at(EFFECT_BATS_SWIRL_UP, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
        obj->state = cackletta_bats_prepare;
    }
}

/* She does not come back. */
static void cackletta_bats_end(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

static void bat_mario_hover(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(obj);
    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 184, 92, 24);
            path_set_speed(obj, 0x180);
        }

        obj->state = bat_mario_near;
    }
}

static void bat_mario_near(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(obj);
    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 144, 92, 10);
            path_set_speed(obj, 0x200);
        }

        obj->state = bat_mario_dive;
    }
}

static void bat_mario_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}

static void bat_luigi_hover(struct Actor *obj)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);
    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 170, 124, 24);
            path_set_speed(obj, 0x180);
        }

        obj->state = bat_luigi_near;
    }
}

static void bat_luigi_near(struct Actor *obj)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);
    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 130, 124, 10);
            path_set_speed(obj, 0x200);
        }

        obj->state = bat_luigi_dive;
    }
}

static void bat_luigi_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}

static void bat_middle_hover(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);
    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 177, 108, 24);
            path_set_speed(obj, 0x100);
        }

        obj->state = bat_middle_near;
    }
}

static void bat_middle_near(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);
    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 137, 108, 10);
            path_set_speed(obj, 0x140);
        }

        obj->state = bat_middle_dive;
    }
}

static void bat_middle_dive(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);
    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            path_set_end_on_screen(obj, 47, 108, 10);
            path_set_speed(obj, 0x14C);
        }

        obj->state = bat_middle_leave;
    }
}

static void bat_middle_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}
