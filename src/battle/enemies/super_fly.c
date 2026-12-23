/* Attack of the Super Fly. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/enemies/super_fly.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "system/sound.h"

enum SuperFlyAction
{
    SUPER_FLY_FLIES = 2,
    SUPER_FLY_HOPS = 3,
    SUPER_FLY_LANDS = 4
};

void super_fly_hop_approach(struct Actor *obj)
{
    s32 groundH;

    HOP_TO(obj, obj->target->part->homeX + PIXELS(52), obj->target->part->homeY, obj->target->part->homeZ,
           PIXELS(4), 0x400);
    play_sound(SE_ENEMY_FLAP, -1);
    sprite_set_action(obj, SUPER_FLY_FLIES, 0, 0);
    obj->state = super_fly_hop_approach_fly;
}

void super_fly_hop_approach_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, 0, 0);
        obj->work.hops.left = RANDOM(3);
        obj->timer = 8;
        obj->state = super_fly_hop_next;
    }
}

/* It hops on the spot up to twice before it comes nearer. */
void super_fly_hop_next(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        if (--obj->work.hops.left >= 0)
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
            obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, (obj->targetX - obj->baseX) / 2,
                                        (obj->targetY - obj->baseY) / 2, (groundH - obj->baseZ) / 2,
                                        PIXELS(8), 0x200, 0xFD, NULL);
            play_sound(SE_ENEMY_FLAP, -1);
            sprite_set_action(obj, SUPER_FLY_HOPS, 0, 0);
            obj->state = super_fly_hop_halfway_fly;
        }
    }
}

void super_fly_hop_halfway_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, 0, 0);
        obj->timer = 8;
        obj->state = super_fly_hop_onto_hero;
    }
}

void super_fly_hop_onto_hero(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        HOP_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, PIXELS(8),
               0x200);
        play_sound(SE_ENEMY_FLAP, -1);
        sprite_set_action(obj, SUPER_FLY_HOPS, 0, 0);
        obj->state = super_fly_hop_onto_hero_fly;
    }
}

void super_fly_hop_onto_hero_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, SUPER_FLY_LANDS, 0, 0);
        obj->timer = 0x10;
        obj->state = super_fly_hop_home;
    }
}

void super_fly_hop_home(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        contact_list_remove(obj);
        HOP_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, PIXELS(4), 0x400);
        play_sound(SE_ENEMY_FLAP, -1);
        sprite_set_action(obj, SUPER_FLY_FLIES, 0, 0);
        obj->state = super_fly_hop_home_fly;
    }
}

void super_fly_hop_home_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
        actor_end_attack(obj);
}

void super_fly_hop_in_place_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->timer = 8;
        obj->state = super_fly_hop_next;
    }
}

void super_fly_hop_in_place(struct Actor *obj)
{
    s32 groundH;

    HOP_TO(obj, obj->baseX, obj->baseY, obj->baseZ, PIXELS(12), 0x200);
    play_sound(SE_ENEMY_FLAP, -1);
    sprite_set_action(obj, SUPER_FLY_HOPS, 0, 0);
    obj->state = super_fly_hop_in_place_fly;
}

u32 super_fly_hop(struct Actor *obj)
{
    obj->state = super_fly_hop_start;
    return 1;
}

void super_fly_hop_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
        obj->state = super_fly_hop_approach;
}
