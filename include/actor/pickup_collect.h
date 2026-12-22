#ifndef GUARD_ACTOR_PICKUP_COLLECT_H
#define GUARD_ACTOR_PICKUP_COLLECT_H

#include "global.h"

struct TransObj;
struct TileRing;

/* Pickups that fall to the ground and are collected by either hero. */

u32 obj_behavior_e1a0(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);
u32 obj_behavior_e160(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);

#endif /* GUARD_ACTOR_PICKUP_COLLECT_H */
