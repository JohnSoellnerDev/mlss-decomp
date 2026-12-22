#ifndef GUARD_ACTOR_PICKUP_COLLECT_H
#define GUARD_ACTOR_PICKUP_COLLECT_H

#include "global.h"

struct CartObj;
struct TileRing;

/* The diamonds of the mine cart game. */

u32 cart_diamond_update(struct CartObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);
u32 cart_late_diamond_update(struct CartObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_PICKUP_COLLECT_H */
