#ifndef GUARD_MINIGAME_PICKUP_STEPS_H
#define GUARD_MINIGAME_PICKUP_STEPS_H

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

#endif /* GUARD_MINIGAME_PICKUP_STEPS_H */
