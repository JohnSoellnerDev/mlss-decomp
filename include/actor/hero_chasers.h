#ifndef GUARD_ACTOR_HERO_CHASERS_H
#define GUARD_ACTOR_HERO_CHASERS_H

#include "global.h"

struct CartObj;

/* The walker and the flyer, two enemies of the second transition scene that go for hero A. */

u32 cart_ground_bat_update(struct CartObj *obj, void *view, u16 gravity, u32 unused, u32 msg);
u32 cart_homing_bat_update(struct CartObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg);

#endif /* GUARD_ACTOR_HERO_CHASERS_H */
