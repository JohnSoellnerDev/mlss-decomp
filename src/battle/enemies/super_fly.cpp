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
#include "struct/battle_sound.h"
#include "struct/map_units.h"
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

static void super_fly_hop_approach_fly(struct Actor *obj);
static void super_fly_hop_next(struct Actor *obj);
static void super_fly_hop_halfway_fly(struct Actor *obj);
static void super_fly_hop_onto_hero(struct Actor *obj);
static void super_fly_hop_onto_hero_fly(struct Actor *obj);
static void super_fly_hop_home(struct Actor *obj);
static void super_fly_hop_home_fly(struct Actor *obj);
static void super_fly_hop_start(struct Actor *obj);
static void super_fly_hop_in_place(struct Actor *obj);

static void super_fly_hop_approach(struct Actor *obj)
{
    s32 groundH;

    obj->targetX = obj->target->part->homeX + PIXELS(52);
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = groundH = obj->target->part->homeZ;
    obj->ground = groundH;
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      groundH - obj->baseZ, PIXELS(4), FIXED(4), FIXED(0.99), NULL);
    play_sound(SE_ENEMY_FLAP, -1);
    sprite_set_action(obj, SUPER_FLY_FLIES, SAME_SPRITE, 0);
    obj->state = super_fly_hop_approach_fly;
}

static void super_fly_hop_approach_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, SAME_SPRITE, 0);
        obj->work[HOPS_LEFT] = rand_below(3, mt19937_next());
        obj->timer = 8;

        obj->state = super_fly_hop_next;
    }
}

/* It hops on the spot up to twice before it comes nearer. */
static void super_fly_hop_next(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        if (--obj->work[HOPS_LEFT] >= 0)
        {
            obj->state = super_fly_hop_in_place;
        }
        else
        {
            contact_list_add_enemy(obj);
            obj->targetX = obj->target->part->homeX;
            obj->targetY = obj->target->part->homeY;
            obj->targetZ = groundH = obj->target->part->homeZ;
            obj->ground = groundH;
            obj->dhStep = jump_velocity(&obj->dx, &obj->dy, &obj->dh, (obj->targetX - obj->baseX) / 2,
                                        (obj->targetY - obj->baseY) / 2, (groundH - obj->baseZ) / 2,
                                        PIXELS(8), FIXED(2), FIXED(0.99), NULL);

            play_sound(SE_ENEMY_FLAP, -1);
            sprite_set_action(obj, SUPER_FLY_HOPS, SAME_SPRITE, 0);

            obj->state = super_fly_hop_halfway_fly;
        }
    }
}

static void super_fly_hop_halfway_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, SAME_SPRITE, 0);
        obj->timer = 8;
        obj->state = super_fly_hop_onto_hero;
    }
}

static void super_fly_hop_onto_hero(struct Actor *obj)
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
                          groundH - obj->baseZ, PIXELS(8), FIXED(2), FIXED(0.99), NULL);
        play_sound(SE_ENEMY_FLAP, -1);
        sprite_set_action(obj, SUPER_FLY_HOPS, SAME_SPRITE, 0);
        obj->state = super_fly_hop_onto_hero_fly;
    }
}

static void super_fly_hop_onto_hero_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, SAME_SPRITE, 0);
        obj->timer = 16;
        obj->state = super_fly_hop_home;
    }
}

static void super_fly_hop_home(struct Actor *obj)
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
                          groundH - obj->baseZ, PIXELS(4), FIXED(4), FIXED(0.99), NULL);
        play_sound(SE_ENEMY_FLAP, -1);
        sprite_set_action(obj, SUPER_FLY_FLIES, SAME_SPRITE, 0);

        obj->state = super_fly_hop_home_fly;
    }
}

static void super_fly_hop_home_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->ground)
        actor_end_attack(obj);
}

static void super_fly_hop_in_place_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->timer = 8;
        obj->state = super_fly_hop_next;
    }
}

u32 super_fly_hop(struct Actor *obj)
{
    obj->state = super_fly_hop_start;
    return 1;
}

static void super_fly_hop_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = super_fly_hop_approach;
}

static void super_fly_hop_in_place(struct Actor *obj)
{
    s32 groundH;

    obj->targetX = obj->baseX;
    obj->targetY = obj->baseY;
    obj->targetZ = groundH = obj->baseZ;
    obj->ground = groundH;
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      groundH - obj->baseZ, PIXELS(12), FIXED(2), FIXED(0.99), NULL);
    play_sound(SE_ENEMY_FLAP, -1);
    sprite_set_action(obj, SUPER_FLY_HOPS, SAME_SPRITE, 0);
    obj->state = super_fly_hop_in_place_fly;
}
