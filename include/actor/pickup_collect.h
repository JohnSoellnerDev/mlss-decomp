#ifndef GUARD_ACTOR_PICKUP_COLLECT_H
#define GUARD_ACTOR_PICKUP_COLLECT_H

#include "global.h"

struct CartObj;
struct TileRing;

/* The two coins of the second transition scene. Variant 0 is for hero A, 1 for hero B. */

u32 cart_diamond_update(struct CartObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);
u32 cart_late_diamond_update(struct CartObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_PICKUP_COLLECT_H */
