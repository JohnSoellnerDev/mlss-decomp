#ifndef GUARD_ACTOR_PICKUP_STEPS_H
#define GUARD_ACTOR_PICKUP_STEPS_H

#include "global.h"
#include "minigame/cart_obj.h"
#include "minigame/tile_ring.h"
#include "struct/sprite.h"
#include "struct/cart_obj.h"

/* Steps shared by the diamonds and the battery of the mine cart game and its older version. */

/* CartObj.state of a pickup */
enum PickupState
{
    PICKUP_IDLE = 0,
    PICKUP_COLLECTED = 1, /* pops up out of the hero that took it */
    PICKUP_WAITING = 2,   /* lies on the ground until its hero touches it */
    PICKUP_LANDING = 3,   /* falls until it reaches the ground */
    PICKUP_LEAVING = 4,   /* falls out of the screen */
};

/* Upward speed a pickup jumps with (8.8 fixed point) */
#define PICKUP_JUMP_SPEED -0x190

/* Jump so that it comes down where the hero will be in 90 frames. */
static inline void pickup_jump_to(struct CartObj *obj, struct CartObj *hero)
{
    obj->speedX = (hero->pos.x + hero->speedX * 90 - obj->pos.x) / 90;
    obj->speedY = PICKUP_JUMP_SPEED;
    obj->state = PICKUP_LANDING;
}

/* Fall until it reaches the ground, then wait there. */
static inline void pickup_land(struct CartObj *obj, struct TileRing *ground, s16 gravity)
{
    cart_obj_fall(obj, gravity);
    if (obj->pos.y > PIXELS(tile_ring_ground_y(ground, obj->pos.x)))
    {
        obj->pos.y = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
        obj->state = PICKUP_WAITING;
    }
}

/* Whether the pickup's jump is at its top: the whole pixels of its speed are 0. */
#define PICKUP_AT_TOP(obj) (((s8 *)&(obj)->speedY)[1] == 0)

/* Pop up out of the hero that took it. */
#define PICKUP_POP_OUT(obj, hero, newDepth)          \
    (obj)->speedY = PICKUP_JUMP_SPEED;               \
    (obj)->speedX = (hero)->speedX;                  \
    (obj)->pos.x = (hero)->pos.x;                    \
    cart_obj_get_sprite(obj)->depth = (newDepth);    \
    cart_obj_set_anim(obj, CART_ANIM_DIAMOND_TAKEN); \
    (obj)->state = PICKUP_COLLECTED

#endif /* GUARD_ACTOR_PICKUP_STEPS_H */
