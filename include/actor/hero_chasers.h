#ifndef GUARD_ACTOR_HERO_CHASERS_H
#define GUARD_ACTOR_HERO_CHASERS_H

#include "global.h"

struct CartObj;

/* The two bats of the mine cart game. */

u32 cart_ground_bat_update(struct CartObj *obj, void *view, u16 gravity, u32 unused, u32 msg);
u32 cart_homing_bat_update(struct CartObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg);

#endif /* GUARD_ACTOR_HERO_CHASERS_H */
