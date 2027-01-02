/* Attack of the Super Fly. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/enemies/super_fly.h"
#include "battle/enemies/unpacking.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "system/sound.h"

/* how often a Super Fly still hops on the spot */
enum HopsWork
{
    HOPS_LEFT = 3
};

enum SuperFlyAction
{
    SUPER_FLY_FLIES = 2,
    SUPER_FLY_HOPS = 3,
    SUPER_FLY_LANDS = 4
};

static void super_fly_hop_approach_fly(Actor *obj);
static void super_fly_hop_next(Actor *obj);
static void super_fly_hop_halfway_fly(Actor *obj);
static void super_fly_hop_onto_hero(Actor *obj);
static void super_fly_hop_onto_hero_fly(Actor *obj);
static void super_fly_hop_home(Actor *obj);
static void super_fly_hop_home_fly(Actor *obj);
static void super_fly_hop_start(Actor *obj);
static void super_fly_hop_in_place(Actor *obj);

static void super_fly_hop_approach(Actor *obj)
{
    s32 groundH;

    obj->targetX = obj->target->part->homeX + 52 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = groundH = obj->target->part->homeZ;
    obj->ground = groundH;
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      groundH - obj->baseZ, 4 * ONE_PIXEL, Q8(4.0), Q8(0.99), NULL);

    play_sound(SE_ENEMY_FLAP, -1);
    sprite_set_action(obj, SUPER_FLY_FLIES, SAME_SPRITE, 0);
    obj->state = super_fly_hop_approach_fly;
}

static void super_fly_hop_approach_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, SAME_SPRITE, 0);
        obj->work[HOPS_LEFT] = rand_below(3, mt19937_next());
        obj->timer = 8;
        obj->state = super_fly_hop_next;
    }
}

/* It hops on the spot up to twice before it comes nearer. */
static void super_fly_hop_next(Actor *obj)
{
    if (--obj->timer < 0)
    {
        if (--obj->work[HOPS_LEFT] >= 0)
        {
            obj->state = super_fly_hop_in_place;
        }
        else
        {
            s32 groundH;

            contact_list_add_enemy(obj);
            obj->targetX = obj->target->part->homeX;
            obj->targetY = obj->target->part->homeY;
            obj->targetZ = groundH = obj->target->part->homeZ;
            obj->ground = groundH;
            obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, (obj->targetX - obj->baseX) / 2,
                                        (obj->targetY - obj->baseY) / 2, (groundH - obj->baseZ) / 2,
                                        8 * ONE_PIXEL, Q8(2.0), Q8(0.99), NULL);

            play_sound(SE_ENEMY_FLAP, -1);
            sprite_set_action(obj, SUPER_FLY_HOPS, SAME_SPRITE, 0);
            obj->state = super_fly_hop_halfway_fly;
        }
    }
}

static void super_fly_hop_halfway_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, SAME_SPRITE, 0);
        obj->timer = 8;
        obj->state = super_fly_hop_onto_hero;
    }
}

static void super_fly_hop_onto_hero(Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = groundH = obj->target->part->homeZ;
        obj->ground = groundH;
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                          groundH - obj->baseZ, 8 * ONE_PIXEL, Q8(2.0), Q8(0.99), NULL);

        play_sound(SE_ENEMY_FLAP, -1);
        sprite_set_action(obj, SUPER_FLY_HOPS, SAME_SPRITE, 0);
        obj->state = super_fly_hop_onto_hero_fly;
    }
}

static void super_fly_hop_onto_hero_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
    {
        obj->pos.z = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, SAME_SPRITE, 0);
        obj->timer = 16;
        obj->state = super_fly_hop_home;
    }
}

static void super_fly_hop_home(Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        contact_list_remove(obj);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = groundH = obj->part->homeZ;
        obj->ground = groundH;
        obj->dhStep =
            jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                          groundH - obj->baseZ, 4 * ONE_PIXEL, Q8(4.0), Q8(0.99), NULL);

        play_sound(SE_ENEMY_FLAP, -1);
        sprite_set_action(obj, SUPER_FLY_FLIES, SAME_SPRITE, 0);
        obj->state = super_fly_hop_home_fly;
    }
}

static void super_fly_hop_home_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
        actor_end_attack(obj);
}

static void super_fly_hop_in_place_fly(Actor *obj)
{
    obj->dx = obj->dx * Q8(0.99) / 256;
    obj->dy = obj->dy * Q8(0.99) / 256;
    obj->dh += obj->dhStep;
    obj->pos.x = obj->baseX + obj->dx;
    obj->pos.y = obj->baseY + obj->dy;
    obj->pos.z = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->pos.z <= obj->ground)
    {
        obj->timer = 8;
        obj->state = super_fly_hop_next;
    }
}

bool super_fly_hop(Actor *obj)
{
    obj->state = super_fly_hop_start;
    return true;
}

static void super_fly_hop_start(Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = super_fly_hop_approach;
}

static void super_fly_hop_in_place(Actor *obj)
{
    s32 groundH;

    obj->targetX = obj->baseX;
    obj->targetY = obj->baseY;
    obj->targetZ = groundH = obj->baseZ;
    obj->ground = groundH;
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      groundH - obj->baseZ, 12 * ONE_PIXEL, Q8(2.0), Q8(0.99), NULL);

    play_sound(SE_ENEMY_FLAP, -1);
    sprite_set_action(obj, SUPER_FLY_HOPS, SAME_SPRITE, 0);
    obj->state = super_fly_hop_in_place_fly;
}
