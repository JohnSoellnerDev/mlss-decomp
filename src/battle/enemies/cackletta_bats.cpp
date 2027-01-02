/* Attack of Cackletta in her first battle: bats that fly in rows. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "struct/sound_ids.h"
#include "system/interwork_glue.h"
#include "battle/damage.h"
#include "battle/enemies/cackletta.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

static void cackletta_bats_send(Actor *obj);
static void bat_mario_start(Actor *obj);
static void bat_luigi_start(Actor *obj);
static void bat_middle_start(Actor *obj);
static void cackletta_bats_start(Actor *obj);
static void cackletta_bats_dissolve(Actor *obj);
static void cackletta_bats_end(Actor *obj);

static void bat_mario_hover(Actor *obj);
static void bat_mario_near(Actor *obj);
static void bat_mario_leave(Actor *obj);
static void bat_luigi_hover(Actor *obj);
static void bat_luigi_near(Actor *obj);
static void bat_luigi_leave(Actor *obj);
static void bat_middle_hover(Actor *obj);
static void bat_middle_near(Actor *obj);
static void bat_middle_dive(Actor *obj);
static void bat_middle_leave(Actor *obj);

/* vx counts for the bats that fly at Mario, vy for those at Luigi: bats left << 8 | frames to the next. vz is
 * the time to the next bat that flies between them. */
static void cackletta_bats_prepare(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_hide(obj->sprite);

        if (obj->part->hp != 0)
        {
            obj->motionStart = DIV(PATH_END, 32);
            obj->progress = 0;
            obj->arrived = 0;
        }

        s32 period = rand_below(20, mt19937_next()) + 70;
        s32 phase = rand_below(period, mt19937_next());
        obj->pos.vx = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        s32 half = period / 2;
        s32 phaseB = phase - half;

        if (phase < half)
            phaseB = phase + half;

        phase = phaseB;
        obj->pos.vy = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        obj->pos.vz = rand_below(15, mt19937_next()) + 35;
        obj->state = cackletta_bats_send;
    }
}

/* Bats are sent one after another: at Mario, at Luigi, and then one to the middle when the counters are
 * used up. */
static void cackletta_bats_send(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(obj);

    if (obj->arrived)
    {
        /* the counter for Mario's bats counts down */
        if (obj->pos.vx & 0xFF)
        {
            obj->pos.vx--;
        }
        else if (obj->pos.vx & 0xFF00)
        {
            obj->pos.vx -= 0x100;
            s32 delay = rand_below(20, mt19937_next()) + 70;
            obj->pos.vx = delay + obj->pos.vx;

            /* the middle bat waits 35 to 49 frames */
            delay = rand_below(15, mt19937_next()) + 35;
            obj->pos.vz = delay + obj->pos.vz;
            obj->target = mario;
            Actor *shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_mario_start;
            shot->state(shot);
        }

        /* the counter for Luigi's bats counts down */
        if (obj->pos.vy & 0xFF)
        {
            obj->pos.vy--;
        }
        else if (obj->pos.vy & 0xFF00)
        {
            obj->pos.vy -= 0x100;
            s32 delay = rand_below(20, mt19937_next()) + 70;
            obj->pos.vy = delay + obj->pos.vy;

            delay = rand_below(15, mt19937_next()) + 35;
            obj->pos.vz = delay + obj->pos.vz;
            obj->target = luigi;
            Actor *shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_luigi_start;
            shot->state(shot);
        }

        /* the counter for the middle bat counts down */
        if (obj->pos.vz != 0)
        {
            obj->pos.vz -= 1;
        }
        else if (obj->pos.vx != 0 && obj->pos.vy != 0)
        {
            s32 delay = rand_below(15, mt19937_next()) + 35;

            obj->pos.vz = delay + obj->pos.vz;
            obj->target = NULL;
            Actor *shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_middle_start;
            shot->state(shot);
        }

        /* when all counters are empty, the pattern ends */
        if ((obj->pos.vx | obj->pos.vy | obj->pos.vz) == 0)
            obj->state = cackletta_bats_end;
    }
}

static void bat_mario_start(Actor *obj)
{
    obj->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL;
    obj->baseX = obj->pos.x;
    obj->pos.z = 120 * ONE_PIXEL;
    obj->baseZ = 120 * ONE_PIXEL;
    obj->shadow = 1;

    if (obj->part->hp != 0)
    {
        obj->set_end_on_screen(224, 92, 60);
        path_set_speed(obj, Q8(1.25));
    }

    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);
    obj->state = bat_mario_hover;
}

/* Down at the hero it is meant for; without one it only passes. */
static void bat_mario_dive(Actor *obj)
{
    Actor *const mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *partner = obj->target;
    path_step(obj);

    if (obj->arrived)
    {
        if (partner != NULL)
            contact_list_add(obj, NULL);

        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(54, 92, 10);
            path_set_speed(obj, Q8(2.75));
        }

        obj->state = bat_mario_leave;
    }
}

static void bat_luigi_start(Actor *obj)
{
    obj->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL;
    obj->baseX = obj->pos.x;
    obj->pos.z = 120 * ONE_PIXEL;
    obj->baseZ = 120 * ONE_PIXEL;

    if (obj->part->hp != 0)
    {
        obj->set_end_on_screen(210, 124, 60);
        path_set_speed(obj, Q8(1.25));
    }

    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);
    obj->state = bat_luigi_hover;
}

/* Down at the hero it is meant for; without one it only passes. */
static void bat_luigi_dive(Actor *obj)
{
    Actor *const luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *partner = obj->target;
    path_step(obj);

    if (obj->arrived)
    {
        if (partner != NULL)
            contact_list_add(obj, NULL);

        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(40, 124, 10);
            path_set_speed(obj, Q8(2.75));
        }

        obj->state = bat_luigi_leave;
    }
}

static void bat_middle_start(Actor *obj)
{
    obj->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 256 * ONE_PIXEL;
    obj->baseX = obj->pos.x;
    obj->pos.z = 120 * ONE_PIXEL;
    obj->baseZ = 120 * ONE_PIXEL;

    if (obj->part->hp != 0)
    {
        obj->set_end_on_screen(217, 108, 60);
        path_set_speed(obj, Q8(0.75));
    }

    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);
    obj->state = bat_middle_hover;
}

bool cackletta_bats(Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_bats_start;
    obj->motionSpeed = Q8(1.0);
    return true;
}

static void cackletta_bats_start(Actor *obj)
{
    sprite_set_action(obj, CACKLETTA_WRAPS_UP, SPRITE_CACKLETTA_FRONT, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = cackletta_bats_dissolve;
}

static void cackletta_bats_dissolve(Actor *obj)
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
static void cackletta_bats_end(Actor *obj)
{
    if (obj->child == NULL)
    {
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

static void bat_mario_hover(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(obj);

    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(184, 92, 24);
            path_set_speed(obj, Q8(1.5));
        }

        obj->state = bat_mario_near;
    }
}

static void bat_mario_near(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;

    path_step(obj);

    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(144, 92, 10);
            path_set_speed(obj, Q8(2.0));
        }

        obj->state = bat_mario_dive;
    }
}

static void bat_mario_leave(Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}

static void bat_luigi_hover(Actor *obj)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);

    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(170, 124, 24);
            path_set_speed(obj, Q8(1.5));
        }

        obj->state = bat_luigi_near;
    }
}

static void bat_luigi_near(Actor *obj)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);

    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(130, 124, 10);
            path_set_speed(obj, Q8(2.0));
        }

        obj->state = bat_luigi_dive;
    }
}

static void bat_luigi_leave(Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}

static void bat_middle_hover(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);

    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(177, 108, 24);
            path_set_speed(obj, Q8(1.0));
        }

        obj->state = bat_middle_near;
    }
}

static void bat_middle_near(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);

    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(137, 108, 10);
            path_set_speed(obj, Q8(1.25));
        }

        obj->state = bat_middle_dive;
    }
}

static void bat_middle_dive(Actor *obj)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(obj);

    if (obj->arrived)
    {
        if (obj->part->hp != 0)
        {
            obj->set_end_on_screen(47, 108, 10);
            path_set_speed(obj, Q8(1.3));
        }

        obj->state = bat_middle_leave;
    }
}

static void bat_middle_leave(Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}
